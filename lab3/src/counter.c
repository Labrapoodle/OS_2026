#include "counter.h"

#include <pthread.h>
#include <stdlib.h>

/** Общее состояние потоков: счётчик и все виды блокировок. */
typedef struct {
    volatile long counter; /* volatile, чтобы компилятор не склеил цикл в одно сложение */
    long iterations;
    sync_mode_t mode;
    pthread_mutex_t mutex;
    pthread_spinlock_t spinlock;
    pthread_rwlock_t rwlock;
} shared_counter_t;

/**
 * @brief Инициализирует все блокировки.
 * @param shared Общее состояние.
 * @return 0 при успехе, -1 при ошибке.
 */
static int init_locks(shared_counter_t *shared)
{
    if (pthread_mutex_init(&shared->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_spin_init(&shared->spinlock, PTHREAD_PROCESS_PRIVATE) != 0) {
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }
    if (pthread_rwlock_init(&shared->rwlock, NULL) != 0) {
        pthread_spin_destroy(&shared->spinlock);
        pthread_mutex_destroy(&shared->mutex);
        return -1;
    }
    return 0;
}

/**
 * @brief Уничтожает все блокировки.
 * @param shared Общее состояние.
 */
static void destroy_locks(shared_counter_t *shared)
{
    pthread_rwlock_destroy(&shared->rwlock);
    pthread_spin_destroy(&shared->spinlock);
    pthread_mutex_destroy(&shared->mutex);
}

/**
 * @brief Захватывает блокировку, выбранную в shared->mode.
 * @param shared Общее состояние.
 */
static void lock_counter(shared_counter_t *shared)
{
    switch (shared->mode) {
    case SYNC_MUTEX:
        pthread_mutex_lock(&shared->mutex);
        break;
    case SYNC_SPINLOCK:
        pthread_spin_lock(&shared->spinlock);
        break;
    case SYNC_RWLOCK:
        pthread_rwlock_wrlock(&shared->rwlock);
        break;
    case SYNC_NONE:
        break;
    }
}

/**
 * @brief Освобождает блокировку, выбранную в shared->mode.
 * @param shared Общее состояние.
 */
static void unlock_counter(shared_counter_t *shared)
{
    switch (shared->mode) {
    case SYNC_MUTEX:
        pthread_mutex_unlock(&shared->mutex);
        break;
    case SYNC_SPINLOCK:
        pthread_spin_unlock(&shared->spinlock);
        break;
    case SYNC_RWLOCK:
        pthread_rwlock_unlock(&shared->rwlock);
        break;
    case SYNC_NONE:
        break;
    }
}

/**
 * @brief Тело потока: многократно увеличивает общий счётчик на 1.
 * @param arg Указатель на shared_counter_t.
 * @return NULL.
 */
static void *increment_worker(void *arg)
{
    shared_counter_t *shared = arg;
    for (long i = 0; i < shared->iterations; i++) {
        lock_counter(shared);
        shared->counter++;
        unlock_counter(shared);
    }
    return NULL;
}

long run_counter_threads(sync_mode_t mode, int thread_count, long iterations_per_thread)
{
    if (thread_count <= 0 || iterations_per_thread < 0) {
        return -1;
    }
    pthread_t *threads = malloc(sizeof(*threads) * (size_t)thread_count);
    if (threads == NULL) {
        return -1;
    }
    shared_counter_t shared = {.iterations = iterations_per_thread, .mode = mode};
    if (init_locks(&shared) != 0) {
        free(threads);
        return -1;
    }

    int created = 0;
    for (; created < thread_count; created++) {
        if (pthread_create(&threads[created], NULL, increment_worker, &shared) != 0) {
            break;
        }
    }
    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }

    long result = shared.counter;
    destroy_locks(&shared);
    free(threads);
    return created == thread_count ? result : -1;
}
