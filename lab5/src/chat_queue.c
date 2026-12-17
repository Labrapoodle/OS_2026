#include "chat_queue.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define MILLISECONDS_IN_SECOND 1000
#define NANOSECONDS_IN_MILLISECOND 1000000L
#define NANOSECONDS_IN_SECOND 1000000000L

int chat_message_init(chat_message_t *message, chat_message_kind_t kind, const char *text)
{
    if (message == NULL || text == NULL) {
        return -1;
    }
    if (strlen(text) >= CHAT_MAX_TEXT_LENGTH) {
        return -1;
    }
    memset(message, 0, sizeof(*message));
    message->kind = kind;
    snprintf(message->text, sizeof(message->text), "%s", text);
    return 0;
}

mqd_t chat_queue_create(const char *name)
{
    struct mq_attr attributes;
    memset(&attributes, 0, sizeof(attributes));
    attributes.mq_maxmsg = CHAT_QUEUE_CAPACITY;
    attributes.mq_msgsize = (long)sizeof(chat_message_t);

    mqd_t queue = mq_open(name, O_CREAT | O_EXCL | O_RDWR, S_IRUSR | S_IWUSR, &attributes);
    if (queue == (mqd_t)-1) {
        return (mqd_t)-1;
    }
    if (mq_unlink(name) == -1) {
        int unlink_error = errno;
        mq_close(queue);
        errno = unlink_error;
        return (mqd_t)-1;
    }
    return queue;
}

chat_queue_status_t chat_queue_send(mqd_t queue, const chat_message_t *message)
{
    if (message == NULL) {
        return CHAT_QUEUE_ERROR;
    }
    if (mq_send(queue, (const char *)message, sizeof(*message), 0) == -1) {
        return CHAT_QUEUE_ERROR;
    }
    return CHAT_QUEUE_OK;
}

/**
 * @brief Вычисляет абсолютный момент времени (CLOCK_REALTIME) через timeout_ms от текущего.
 * @param timeout_ms Смещение в миллисекундах (>= 0).
 * @param deadline   Куда записать результат (не NULL).
 * @return 0 при успехе, -1 если не удалось прочитать часы.
 */
static int compute_deadline(int timeout_ms, struct timespec *deadline)
{
    if (clock_gettime(CLOCK_REALTIME, deadline) == -1) {
        return -1;
    }
    deadline->tv_sec += timeout_ms / MILLISECONDS_IN_SECOND;
    deadline->tv_nsec += (long)(timeout_ms % MILLISECONDS_IN_SECOND) * NANOSECONDS_IN_MILLISECOND;
    if (deadline->tv_nsec >= NANOSECONDS_IN_SECOND) {
        deadline->tv_sec += 1;
        deadline->tv_nsec -= NANOSECONDS_IN_SECOND;
    }
    return 0;
}

chat_queue_status_t chat_queue_receive(mqd_t queue, chat_message_t *message, int timeout_ms)
{
    if (message == NULL || timeout_ms < 0) {
        return CHAT_QUEUE_ERROR;
    }
    struct timespec deadline;
    if (compute_deadline(timeout_ms, &deadline) == -1) {
        return CHAT_QUEUE_ERROR;
    }

    ssize_t received_size = mq_timedreceive(queue, (char *)message, sizeof(*message), NULL, &deadline);
    if (received_size == -1) {
        return (errno == ETIMEDOUT || errno == EINTR) ? CHAT_QUEUE_TIMEOUT : CHAT_QUEUE_ERROR;
    }
    if ((size_t)received_size != sizeof(*message)) {
        return CHAT_QUEUE_ERROR;
    }
    message->text[CHAT_MAX_TEXT_LENGTH - 1] = '\0';
    return CHAT_QUEUE_OK;
}
