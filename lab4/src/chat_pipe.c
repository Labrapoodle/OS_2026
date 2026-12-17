#include "chat_pipe.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int chat_pipes_create(chat_pipes *pipes)
{
    if (pipes == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (pipe(pipes->parent_to_child) != 0) {
        return -1;
    }
    if (pipe(pipes->child_to_parent) != 0) {
        int saved_errno = errno;
        close(pipes->parent_to_child[0]);
        close(pipes->parent_to_child[1]);
        errno = saved_errno;
        return -1;
    }
    return 0;
}

/**
 * @brief Записывает все байты, повторяя запись после прерывания и
 *        частичной записи.
 * @param fd   Дескриптор для записи.
 * @param data Данные.
 * @param size Количество байт.
 * @return 0 при успехе, -1 при ошибке (errno установлен).
 */
static int write_all(int fd, const char *data, size_t size)
{
    size_t written_total = 0;
    while (written_total < size) {
        ssize_t written = write(fd, data + written_total, size - written_total);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        written_total += (size_t)written;
    }
    return 0;
}

int chat_message_send(int write_fd, const char *text)
{
    if (text == NULL || strchr(text, '\n') != NULL) {
        errno = EINVAL;
        return -1;
    }
    size_t length = strlen(text);
    if (length > CHAT_MESSAGE_MAX_LENGTH) {
        errno = EMSGSIZE;
        return -1;
    }
    char frame[CHAT_MESSAGE_MAX_LENGTH + 2];
    int frame_length = snprintf(frame, sizeof frame, "%s\n", text);
    if (frame_length < 0) {
        return -1;
    }
    return write_all(write_fd, frame, (size_t)frame_length);
}

chat_receive_status chat_message_receive(int read_fd, char *buffer, size_t capacity)
{
    if (buffer == NULL || capacity == 0) {
        errno = EINVAL;
        return CHAT_RECEIVE_ERROR;
    }
    size_t length = 0;
    int has_data = 0;
    for (;;) {
        char symbol;
        ssize_t bytes_read = read(read_fd, &symbol, 1);
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            return CHAT_RECEIVE_ERROR;
        }
        if (bytes_read == 0) {
            if (!has_data) {
                return CHAT_RECEIVE_CLOSED;
            }
            break;
        }
        has_data = 1;
        if (symbol == '\n') {
            break;
        }
        if (length + 1 < capacity) {
            buffer[length++] = symbol;
        }
    }
    buffer[length] = '\0';
    return CHAT_RECEIVE_MESSAGE;
}
