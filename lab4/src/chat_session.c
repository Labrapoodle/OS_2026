#include "chat_session.h"

#include <string.h>

#include "chat_pipe.h"

/** Итог одного хода участника или собеседника. */
typedef enum {
    /** Ход выполнен, очередь переходит дальше. */
    TURN_DONE,
    /** Ход не состоялся (пустая строка), повторить. */
    TURN_REPEAT,
    /** Диалог завершён штатно. */
    TURN_FINISHED,
    /** Произошла ошибка. */
    TURN_FAILED,
} turn_result;

/**
 * @brief Выполняет ход пользователя: читает строку и отправляет её.
 * @param session Параметры участника.
 * @return Результат хода.
 */
static turn_result run_own_turn(const chat_session *session)
{
    char line[CHAT_MESSAGE_MAX_LENGTH + 1];

    fprintf(session->output, "%s> ", session->own_name);
    fflush(session->output);

    chat_receive_status status = chat_message_receive(session->input_fd, line, sizeof line);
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
static turn_result run_peer_turn(const chat_session *session)
{
    char message[CHAT_MESSAGE_MAX_LENGTH + 1];

    chat_receive_status status = chat_message_receive(session->incoming_fd, message, sizeof message);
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

int chat_session_run(const chat_session *session, bool speaks_first)
{
    turn_result (*const turns[2])(const chat_session *) = {
        run_peer_turn,
        run_own_turn,
    };
    size_t turn_index = speaks_first ? 1U : 0U;

    for (;;) {
        turn_result result = turns[turn_index](session);
        if (result == TURN_FINISHED) {
            return 0;
        }
        if (result == TURN_FAILED) {
            return -1;
        }
        if (result == TURN_DONE) {
            turn_index = 1U - turn_index;
        }
    }
}
