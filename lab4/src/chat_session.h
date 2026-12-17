#ifndef CHAT_SESSION_H
#define CHAT_SESSION_H

#include <stdbool.h>
#include <stdio.h>

/** Команда, завершающая чат для пользователя, который её ввёл. */
#define CHAT_QUIT_COMMAND "/quit"

/** Параметры одного участника чата. */
typedef struct {
    /** Откуда читаются строки пользователя (stdin). */
    int input_fd;
    /** Канал для чтения сообщений собеседника. */
    int incoming_fd;
    /** Канал для отправки сообщений собеседнику. */
    int outgoing_fd;
    /** Куда выводятся приглашение и сообщения. */
    FILE *output;
    /** Имя этого участника для приглашения. */
    const char *own_name;
    /** Имя собеседника для вывода сообщений. */
    const char *peer_name;
} chat_session;

/**
 * @brief Запускает диалог участника: ходы чередуются с собеседником.
 *
 * В свой ход читает строку из input_fd и отправляет её; в ход собеседника
 * ждёт сообщение из incoming_fd и выводит его. Завершается по команде
 * CHAT_QUIT_COMMAND, концу ввода или закрытию канала собеседником.
 *
 * @param session      Параметры участника (не NULL, все поля заданы).
 * @param speaks_first true, если участник ходит первым.
 * @return 0 при штатном завершении, -1 при ошибке чтения/отправки.
 */
int chat_session_run(const chat_session *session, bool speaks_first);

#endif
