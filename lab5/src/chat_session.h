#ifndef CHAT_SESSION_H
#define CHAT_SESSION_H

#include <stdbool.h>
#include <stdio.h>

#include "chat_queue.h"

/** Команда, которой пользователь завершает чат. */
#define CHAT_EXIT_COMMAND "/exit"

/** Как долго (мс) ждать сообщение собеседника до очередной проверки, жив ли он. */
#define CHAT_RECEIVE_POLL_MS 200

/** Итог работы сессии чата. */
typedef enum {
    CHAT_SESSION_OK = 0,        /**< Чат завершён штатно (нами или собеседником). */
    CHAT_SESSION_PEER_LOST = 1, /**< Собеседник завершился, не попрощавшись. */
    CHAT_SESSION_ERROR = 2      /**< Ошибка очереди или неверная конфигурация. */
} chat_session_result_t;

/**
 * Функция проверки, что собеседник ещё работает.
 * Принимает произвольный контекст, возвращает true, если собеседник жив.
 */
typedef bool (*chat_peer_alive_fn)(void *context);

/** Параметры одного участника чата. */
typedef struct {
    const char *own_label;              /**< Имя этого участника в выводе (например, "parent"). */
    const char *peer_label;             /**< Имя собеседника в выводе. */
    mqd_t incoming_queue;               /**< Очередь, из которой читаем сообщения собеседника. */
    mqd_t outgoing_queue;               /**< Очередь, в которую пишем свои сообщения. */
    bool speaks_first;                  /**< true - участник говорит первым. */
    chat_peer_alive_fn is_peer_alive;   /**< Проверка живости собеседника; NULL - считать живым. */
    void *peer_context;                 /**< Контекст для is_peer_alive. */
} chat_session_config_t;

/**
 * @brief Ведёт диалог: участники говорят по очереди, пользователь вводит реплики в терминале.
 *
 * Пока ход у участника, он читает строку из input и отправляет её собеседнику, после чего
 * ход переходит к собеседнику. Пока ход у собеседника, участник ждёт его сообщение в очереди
 * и печатает его в output. Пустые строки пропускаются, слишком длинные отклоняются
 * с сообщением об ошибке. Команда CHAT_EXIT_COMMAND или конец ввода завершают чат
 * и уведомляют собеседника сообщением CHAT_MESSAGE_QUIT.
 *
 * @param config Параметры участника (не NULL).
 * @param input  Откуда читать реплики пользователя (не NULL).
 * @param output Куда выводить приглашения и принятые сообщения (не NULL).
 * @return CHAT_SESSION_OK при штатном завершении, CHAT_SESSION_PEER_LOST если собеседник
 *         пропал, CHAT_SESSION_ERROR при ошибке очереди или неверных аргументах.
 */
chat_session_result_t chat_session_run(const chat_session_config_t *config, FILE *input, FILE *output);

#endif /* CHAT_SESSION_H */
