#include "chat_session.h"

#include <string.h>

#include "chat_pipe.h"

/** Итог одного хода участника или собеседника. */
typedef enum {
    TURN_DONE,     /**< Ход выполнен, очередь переходит дальше. */
    TURN_REPEAT,   /**< Ход не состоялся (пустая строка), повторить. */
    TURN_FINISHED, /**< Диалог завершён штатно. */
    TURN_FAILED    /**< Произошла ошибка. */
} TurnResult;

/**
 * @brief Выполняет ход пользователя: читает строку и отправляет её.
 * @param session Параметры участника.
 * @return Результат хода.
 */
static TurnResult run_own_turn(const ChatSession *session)
{
    char line[CHAT_MESSAGE_MAX_LENGTH + 1];

    fprintf(session->output, "%s> ", session->own_name);
    fflush(session->output);

    ChatReceiveStatus status = chat_message_receive(session->input_fd, line, sizeof line);
    if (status == CHAT_RECEIVE_ERROR) {
        return TURN_FAILED;
    }
    if (status == CHAT_RECEIVE_CLOSED || strcmp(line, CHAT_QUIT_COMMAND) == 0) {
        return TURN_FINISHED;
    }
    if (line[0] == '\0') {
        return TURN_REPEAT;
    }
    if (chat_message_send(session->outgoing_fd, line) != 0) {
        fprintf(session->output, "[сообщение не отправлено: %s недоступен]\n", session->peer_name);
        return TURN_FAILED;
    }
    return TURN_DONE;
}

/**
 * @brief Выполняет ход собеседника: ждёт сообщение и выводит его.
 * @param session Параметры участника.
 * @return Результат хода.
 */
static TurnResult run_peer_turn(const ChatSession *session)
{
    char message[CHAT_MESSAGE_MAX_LENGTH + 1];

    ChatReceiveStatus status = chat_message_receive(session->incoming_fd, message, sizeof message);
    if (status == CHAT_RECEIVE_ERROR) {
        return TURN_FAILED;
    }
    if (status == CHAT_RECEIVE_CLOSED) {
        fprintf(session->output, "\n[%s покинул чат]\n", session->peer_name);
        return TURN_FINISHED;
    }
    fprintf(session->output, "%s: %s\n", session->peer_name, message);
    return TURN_DONE;
}

int chat_session_run(const ChatSession *session, bool speaks_first)
{
    bool is_own_turn = speaks_first;
    for (;;) {
        TurnResult result = is_own_turn ? run_own_turn(session) : run_peer_turn(session);
        if (result == TURN_FINISHED) {
            return 0;
        }
        if (result == TURN_FAILED) {
            return -1;
        }
        if (result == TURN_DONE) {
            is_own_turn = !is_own_turn;
        }
    }
}
