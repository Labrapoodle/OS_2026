#ifndef CHAT_PIPE_H
#define CHAT_PIPE_H

#include <stddef.h>

/** Максимальная длина сообщения в байтах (без завершающего '\n'). */
#define CHAT_MESSAGE_MAX_LENGTH 256

/** Два однонаправленных канала между родителем и потомком. */
typedef struct {
    /** [0] - чтение потомком, [1] - запись родителем. */
    int parent_to_child[2];
    /** [0] - чтение родителем, [1] - запись потомком. */
    int child_to_parent[2];
} chat_pipes;

/** Результат чтения сообщения из канала. */
typedef enum {
    /** Сообщение прочитано. */
    CHAT_RECEIVE_MESSAGE,
    /** Записывающий конец закрыт, данных больше нет. */
    CHAT_RECEIVE_CLOSED,
    /** Ошибка чтения, причина в errno. */
    CHAT_RECEIVE_ERROR,
} chat_receive_status;

/**
 * @brief Создаёт оба канала для обмена между родителем и потомком.
 * @param pipes Структура для дескрипторов (не NULL).
 * @return 0 при успехе, -1 при ошибке (errno установлен, ничего не открыто).
 */
int chat_pipes_create(chat_pipes *pipes);

/**
 * @brief Отправляет одно сообщение в канал.
 * @param write_fd Дескриптор записывающего конца канала.
 * @param text     Текст сообщения без символа '\n' (строка с нулём в конце).
 * @return 0 при успехе, -1 при ошибке: EINVAL (text равен NULL или содержит
 *         '\n'), EMSGSIZE (длина больше CHAT_MESSAGE_MAX_LENGTH), EPIPE
 *         (читатель закрыт) и прочие ошибки write.
 */
int chat_message_send(int write_fd, const char *text);

/**
 * @brief Читает одно сообщение из канала до символа '\n'.
 *
 * Если сообщение длиннее capacity - 1, лишние байты отбрасываются.
 *
 * @param read_fd  Дескриптор читающего конца канала.
 * @param buffer   Буфер для текста; результат завершается нулём.
 * @param capacity Размер буфера в байтах (>= 1).
 * @return CHAT_RECEIVE_MESSAGE, CHAT_RECEIVE_CLOSED при закрытом канале или
 *         CHAT_RECEIVE_ERROR при ошибке (EINVAL при неверных аргументах).
 */
chat_receive_status chat_message_receive(int read_fd, char *buffer, size_t capacity);

#endif
