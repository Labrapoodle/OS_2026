#ifndef CHAT_SESSION_H
#define CHAT_SESSION_H

#include "shm_chat.h"
#include <stdbool.h>
#include <stdio.h>

/** @brief Возвращаемое значение при обработке строки пользовательского ввода. */
typedef enum {
    INPUT_ACTION_CONTINUE = 0, /**< Строка обработана (отправлена или проигнорирована). */
    INPUT_ACTION_QUIT = 1,     /**< Пользователь запросил выход из чата. */
    INPUT_ACTION_ERROR = -1    /**< Ошибка отправки сообщения в разделяемую память. */
} input_action_t;

/**
 * @brief Возвращает читаемую метку роли участника чата.
 * @param role Роль процесса (родитель или потомок).
 * @return Константная строка с именем роли.
 */
const char *chat_role_label(chat_role_t role);

/**
 * @brief Форматирует входящее сообщение для вывода в терминал.
 * @param msg Указатель на полученное сообщение.
 * @param buf Выходной буфер для строки.
 * @param buf_size Размер выходного буфера в байтах.
 * @return 0 при успехе, -1 при некорректных аргументах или нехватке буфера.
 */
int chat_format_message(const chat_message_t *msg, char *buf, size_t buf_size);

/**
 * @brief Обрабатывает одну введённую пользователем строку (команду выхода или текст сообщения).
 * @param handle Дескриптор разделяемой памяти чата.
 * @param sender Роль текущего процесса.
 * @param raw_line Строка ввода (может содержать завершающий '\n').
 * @return Статус обработки строки (INPUT_ACTION_CONTINUE, INPUT_ACTION_QUIT, INPUT_ACTION_ERROR).
 */
input_action_t chat_handle_input_line(shm_chat_handle_t *handle, chat_role_t sender,
                                      const char *raw_line);

/**
 * @brief Выполняет цикл приёма входящих сообщений для заданной роли и печатает их в поток.
 * @param handle Дескриптор разделяемой памяти чата.
 * @param receiver Роль получателя.
 * @param out_stream Поток вывода (обычно stdout).
 * @return 0 при штальном завершении, -1 при критической ошибке чтения.
 */
int chat_receive_loop(shm_chat_handle_t *handle, chat_role_t receiver, FILE *out_stream);

#endif /* CHAT_SESSION_H */