#include "shm_chat.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/**
 * @brief Вычисляет структуру timespec для абсолютного или относительного таймаута.
 * @param timeout_ms Таймаут в миллисекундах (> 0).
 * @param out_ts Указатель на заполняемую структуру timespec.
 * @return 0 при успехе, -1 при ошибке clock_gettime.
 */
static int compute_deadline(int timeout_ms, struct timespec *out_ts)
{
    if (out_ts == NULL || timeout_ms <= 0) {
        errno = EINVAL;
        return -1;
    }
    if (clock_gettime(CLOCK_REALTIME, out_ts) != 0) {
        return -1;
    }
    long sec = timeout_ms / 1000L;
    long nsec = (timeout_ms % 1000L) * 1000000L;
    out_ts->tv_sec += sec;
    out_ts->tv_nsec += nsec;
    if (out_ts->tv_nsec >= 1000000000L) {
        out_ts->tv_sec += 1;
        out_ts->tv_nsec -= 1000000000L;
    }
    return 0;
}

/**
 * @brief Захватывает семафор-мьютекс с повторной попыткой при прерывании сигналом (EINTR).
 * @param mutex Указатель на семафор-мьютекс.
 * @return 0 при успехе, -1 при ошибке.
 */
static int lock_mutex(sem_t *mutex)
{
    while (true) {
        if (sem_wait(mutex) == 0) {
            return 0;
        }
        if (errno != EINTR) {
            return -1;
        }
    }
}

/**
 * @brief Освобождает семафор-мьютекс.
 * @param mutex Указатель на семафор-мьютекс.
 * @return 0 при успехе, -1 при ошибке.
 */
static int unlock_mutex(sem_t *mutex)
{
    if (sem_post(mutex) != 0) {
        return -1;
    }
    return 0;
}

/**
 * @brief Возвращает целевой кольцевой буфер и семафор уведомления для отправителя.
 * @param state Состояние в разделяемой памяти.
 * @param sender Роль отправителя.
 * @param out_ring Указатель на очередь назначения.
 * @param out_sem Указатель на семафор уведомления получателя.
 * @return 0 при успехе, -1 при некорректной роли.
 */
static int select_outgoing_channel(shm_chat_state_t *state, chat_role_t sender, chat_ring_t **out_ring, sem_t **out_sem)
{
    if (state == NULL || out_ring == NULL || out_sem == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (sender == CHAT_ROLE_PARENT) {
        *out_ring = &state->to_child;
        *out_sem = &state->parent_to_child_sem;
        return 0;
    }
    if (sender == CHAT_ROLE_CHILD) {
        *out_ring = &state->to_parent;
        *out_sem = &state->child_to_parent_sem;
        return 0;
    }
    errno = EINVAL;
    return -1;
}

/**
 * @brief Возвращает входящий кольцевой буфер и семафор ожидания для получателя.
 * @param state Состояние в разделяемой памяти.
 * @param receiver Роль получателя.
 * @param out_ring Указатель на входящую очередь.
 * @param out_sem Указатель на семафор ожидания.
 * @return 0 при успехе, -1 при некорректной роли.
 */
static int select_incoming_channel(shm_chat_state_t *state, chat_role_t receiver, chat_ring_t **out_ring,
                                   sem_t **out_sem)
{
    if (state == NULL || out_ring == NULL || out_sem == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (receiver == CHAT_ROLE_CHILD) {
        *out_ring = &state->to_child;
        *out_sem = &state->parent_to_child_sem;
        return 0;
    }
    if (receiver == CHAT_ROLE_PARENT) {
        *out_ring = &state->to_parent;
        *out_sem = &state->child_to_parent_sem;
        return 0;
    }
    errno = EINVAL;
    return -1;
}

/**
 * @brief Проверяет корректность имени сегмента разделяемой памяти.
 * @param name Имя сегмента.
 * @return true, если имя допустимо, иначе false.
 */
static bool is_valid_shm_name(const char *name)
{
    if (name == NULL || name[0] != '/' || name[1] == '\0') {
        return false;
    }
    size_t len = strlen(name);
    return len < SHM_CHAT_NAME_MAX;
}

int shm_chat_create(shm_chat_handle_t *handle, const char *name)
{
    if (handle == NULL || !is_valid_shm_name(name)) {
        errno = EINVAL;
        return -1;
    }

    memset(handle, 0, sizeof(*handle));
    handle->fd = -1;
    snprintf(handle->name, sizeof(handle->name), "%s", name);

    /* Удаляем возможный устаревший объект с тем же именем перед созданием. */
    (void)shm_unlink(name);

    int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, S_IRUSR | S_IWUSR);
    if (fd < 0) {
        return -1;
    }

    if (ftruncate(fd, (off_t)sizeof(shm_chat_state_t)) != 0) {
        int saved_errno = errno;
        close(fd);
        (void)shm_unlink(name);
        errno = saved_errno;
        return -1;
    }

    void *addr = mmap(NULL, sizeof(shm_chat_state_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
        int saved_errno = errno;
        close(fd);
        (void)shm_unlink(name);
        errno = saved_errno;
        return -1;
    }

    shm_chat_state_t *state = (shm_chat_state_t *)addr;
    memset(state, 0, sizeof(*state));

    if (sem_init(&state->mutex, 1, 1U) != 0 || sem_init(&state->parent_to_child_sem, 1, 0U) != 0 ||
        sem_init(&state->child_to_parent_sem, 1, 0U) != 0) {
        int saved_errno = errno;
        (void)sem_destroy(&state->mutex);
        (void)sem_destroy(&state->parent_to_child_sem);
        (void)sem_destroy(&state->child_to_parent_sem);
        munmap(addr, sizeof(shm_chat_state_t));
        close(fd);
        (void)shm_unlink(name);
        errno = saved_errno;
        return -1;
    }

    handle->fd = fd;
    handle->state = state;
    handle->is_owner = true;
    return 0;
}

int shm_chat_open(shm_chat_handle_t *handle, const char *name)
{
    if (handle == NULL || !is_valid_shm_name(name)) {
        errno = EINVAL;
        return -1;
    }

    memset(handle, 0, sizeof(*handle));
    handle->fd = -1;
    snprintf(handle->name, sizeof(handle->name), "%s", name);

    int fd = shm_open(name, O_RDWR, S_IRUSR | S_IWUSR);
    if (fd < 0) {
        return -1;
    }

    void *addr = mmap(NULL, sizeof(shm_chat_state_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return -1;
    }

    handle->fd = fd;
    handle->state = (shm_chat_state_t *)addr;
    handle->is_owner = false;
    return 0;
}

int shm_chat_send(shm_chat_handle_t *handle, chat_role_t sender, const char *text)
{
    if (handle == NULL || handle->state == NULL || text == NULL) {
        errno = EINVAL;
        return -1;
    }

    size_t len = strlen(text);
    if (len == 0U) {
        errno = EINVAL;
        return -1;
    }
    if (len > SHM_CHAT_MSG_MAX) {
        errno = EMSGSIZE;
        return -1;
    }

    chat_ring_t *ring = NULL;
    sem_t *notify_sem = NULL;
    if (select_outgoing_channel(handle->state, sender, &ring, &notify_sem) != 0) {
        return -1;
    }

    if (lock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }

    if (handle->state->stop_requested) {
        (void)unlock_mutex(&handle->state->mutex);
        errno = EPIPE;
        return -1;
    }

    if (ring->count >= SHM_CHAT_QUEUE_CAP) {
        (void)unlock_mutex(&handle->state->mutex);
        errno = ENOSPC;
        return -1;
    }

    chat_message_t *slot = &ring->messages[ring->tail];
    slot->sender = sender;
    memcpy(slot->text, text, len);
    slot->text[len] = '\0';

    ring->tail = (ring->tail + 1U) % SHM_CHAT_QUEUE_CAP;
    ring->count += 1U;

    if (unlock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }

    if (sem_post(notify_sem) != 0) {
        return -1;
    }
    return 0;
}

static int try_pop_message(shm_chat_handle_t *handle, chat_ring_t *ring, chat_message_t *out_msg, bool *stopped)
{
    if (lock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }

    if (ring->count > 0U) {
        *out_msg = ring->messages[ring->head];
        ring->head = (ring->head + 1U) % SHM_CHAT_QUEUE_CAP;
        ring->count -= 1U;
        if (unlock_mutex(&handle->state->mutex) != 0) {
            return -1;
        }
        return 1;
    }

    *stopped = handle->state->stop_requested;
    if (unlock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }
    return 0;
}

static int wait_for_semaphore(sem_t *wait_sem, int timeout_ms, bool *should_retry)
{
    *should_retry = false;

    if (timeout_ms < 0) {
        if (sem_wait(wait_sem) != 0) {
            if (errno == EINTR) {
                *should_retry = true;
                return 0;
            }
            return -1;
        }
        return 1;
    }

    if (timeout_ms == 0) {
        if (sem_trywait(wait_sem) != 0) {
            if (errno == EAGAIN || errno == EINTR) {
                return 0;
            }
            return -1;
        }
        return 1;
    }

    struct timespec deadline;
    if (compute_deadline(timeout_ms, &deadline) != 0) {
        return -1;
    }
    if (sem_timedwait(wait_sem, &deadline) != 0) {
        if (errno == ETIMEDOUT) {
            return 0;
        }
        if (errno == EINTR) {
            *should_retry = true;
            return 0;
        }
        return -1;
    }
    return 1;
}

int shm_chat_recv(shm_chat_handle_t *handle, chat_role_t receiver, chat_message_t *out_msg, int timeout_ms)
{
    if (handle == NULL || handle->state == NULL || out_msg == NULL) {
        errno = EINVAL;
        return -1;
    }

    chat_ring_t *ring = NULL;
    sem_t *wait_sem = NULL;
    if (select_incoming_channel(handle->state, receiver, &ring, &wait_sem) != 0) {
        return -1;
    }

    while (true) {
        bool stopped = false;
        int pop_rc = try_pop_message(handle, ring, out_msg, &stopped);
        if (pop_rc != 0) {
            return pop_rc;
        }
        if (stopped) {
            return 0;
        }

        bool should_retry = false;
        int wait_rc = wait_for_semaphore(wait_sem, timeout_ms, &should_retry);
        if (wait_rc < 0) {
            return -1;
        }
        if (should_retry) {
            continue;
        }
        if (wait_rc == 0 && timeout_ms >= 0) {
            return 0;
        }
    }
}

int shm_chat_request_stop(shm_chat_handle_t *handle)
{
    if (handle == NULL || handle->state == NULL) {
        errno = EINVAL;
        return -1;
    }

    if (lock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }
    handle->state->stop_requested = true;
    if (unlock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }

    /* Будим оба потока/процесса, чтобы они вышли из ожидания на семафоре. */
    (void)sem_post(&handle->state->parent_to_child_sem);
    (void)sem_post(&handle->state->child_to_parent_sem);
    return 0;
}

int shm_chat_is_stopped(shm_chat_handle_t *handle, bool *out_stopped)
{
    if (handle == NULL || handle->state == NULL || out_stopped == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (lock_mutex(&handle->state->mutex) != 0) {
        return -1;
    }
    *out_stopped = handle->state->stop_requested;
    return unlock_mutex(&handle->state->mutex);
}

int shm_chat_close(shm_chat_handle_t *handle)
{
    if (handle == NULL) {
        errno = EINVAL;
        return -1;
    }

    int status = 0;

    if (handle->state != NULL) {
        if (handle->is_owner) {
            if (sem_destroy(&handle->state->mutex) != 0) {
                status = -1;
            }
            if (sem_destroy(&handle->state->parent_to_child_sem) != 0) {
                status = -1;
            }
            if (sem_destroy(&handle->state->child_to_parent_sem) != 0) {
                status = -1;
            }
        }
        if (munmap(handle->state, sizeof(shm_chat_state_t)) != 0) {
            status = -1;
        }
        handle->state = NULL;
    }

    if (handle->fd >= 0) {
        if (close(handle->fd) != 0) {
            status = -1;
        }
        handle->fd = -1;
    }

    if (handle->is_owner && handle->name[0] != '\0') {
        if (shm_unlink(handle->name) != 0 && errno != ENOENT) {
            status = -1;
        }
    }

    handle->is_owner = false;
    handle->name[0] = '\0';
    return status;
}
