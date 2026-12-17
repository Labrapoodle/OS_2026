#include "chat_session.h"

#include <string.h>

/** Размер буфера ввода: текст, перевод строки и завершающий ноль. */
#define CHAT_INPUT_BUFFER_SIZE (CHAT_MAX_TEXT_LENGTH + 2)

/** Результат чтения строки пользователя. */
typedef enum {
    LINE_READ_OK,       /**< Строка прочитана полностью. */
    LINE_READ_EOF,      /**< Ввод закончился. */
    LINE_READ_TOO_LONG  /**< Строка не помещается в буфер и была отброшена до конца. */
} line_read_status_t;

/** Что делать сессии после обработки одного хода. */
typedef enum {
    STEP_STAY,              /**< Остаться в том же ходе (например, пустая строка). */
    STEP_SWITCH_TURN,       /**< Передать ход собеседнику. */
    STEP_FINISH_OK,         /**< Завершить сессию штатно. */
    STEP_FINISH_PEER_LOST,  /**< Завершить: собеседник пропал. */
    STEP_FINISH_ERROR       /**< Завершить: ошибка. */
} session_step_t;

/**
 * @brief Читает одну строку пользователя без символа перевода строки.
 *
 * Если строка длиннее буфера, остаток строки вычитывается и отбрасывается,
 * чтобы он не попал в следующую реплику.
 *
 * @param input       Источник ввода (не NULL).
 * @param buffer      Буфер для строки (не NULL).
 * @param buffer_size Размер буфера в байтах.
 * @return LINE_READ_OK, LINE_READ_EOF или LINE_READ_TOO_LONG.
 */
static line_read_status_t read_input_line(FILE *input, char *buffer, size_t buffer_size)
{
    if (fgets(buffer, (int)buffer_size, input) == NULL) {
        return LINE_READ_EOF;
    }
    size_t length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[length - 1] = '\0';
        return LINE_READ_OK;
    }
    if (feof(input) != 0) {
        return LINE_READ_OK;
    }
    int symbol = getc(input);
    while (symbol != '\n' && symbol != EOF) {
        symbol = getc(input);
    }
    return LINE_READ_TOO_LONG;
}

/**
 * @brief Отправляет собеседнику сообщение о выходе из чата.
 * @param config Параметры участника (не NULL).
 * @return true, если сообщение поставлено в очередь.
 */
static bool send_quit_message(const chat_session_config_t *config)
{
    chat_message_t message;
    if (chat_message_init(&message, CHAT_MESSAGE_QUIT, "") != 0) {
        return false;
    }
    return chat_queue_send(config->outgoing_queue, &message) == CHAT_QUEUE_OK;
}

/**
 * @brief Завершает сессию от своего имени: уведомляет собеседника.
 * @param config Параметры участника (не NULL).
 * @return STEP_FINISH_OK или STEP_FINISH_ERROR, если уведомление не отправилось.
 */
static session_step_t finish_by_ourselves(const chat_session_config_t *config)
{
    return send_quit_message(config) ? STEP_FINISH_OK : STEP_FINISH_ERROR;
}

/**
 * @brief Выполняет ход этого участника: читает реплику и отправляет её.
 * @param config Параметры участника (не NULL).
 * @param input  Источник реплик (не NULL).
 * @param output Приёмник приглашений и сообщений об ошибках (не NULL).
 * @return Действие, которое должна выполнить сессия дальше.
 */
static session_step_t run_own_turn(const chat_session_config_t *config, FILE *input, FILE *output)
{
    fprintf(output, "[%s] > ", config->own_label);
    fflush(output);

    char line[CHAT_INPUT_BUFFER_SIZE];
    line_read_status_t read_status = read_input_line(input, line, sizeof(line));
    if (read_status == LINE_READ_EOF) {
        fprintf(output, "\n");
        return finish_by_ourselves(config);
    }
    if (read_status == LINE_READ_TOO_LONG) {
        fprintf(output, "[система] сообщение слишком длинное (максимум %d байт)\n", CHAT_MAX_TEXT_LENGTH - 1);
        return STEP_STAY;
    }
    if (line[0] == '\0') {
        return STEP_STAY;
    }
    if (strcmp(line, CHAT_EXIT_COMMAND) == 0) {
        return finish_by_ourselves(config);
    }

    chat_message_t message;
    if (chat_message_init(&message, CHAT_MESSAGE_TEXT, line) != 0) {
        fprintf(output, "[система] сообщение слишком длинное (максимум %d байт)\n", CHAT_MAX_TEXT_LENGTH - 1);
        return STEP_STAY;
    }
    if (chat_queue_send(config->outgoing_queue, &message) != CHAT_QUEUE_OK) {
        return STEP_FINISH_ERROR;
    }
    return STEP_SWITCH_TURN;
}

/**
 * @brief Выполняет ход собеседника: ждёт его сообщение и печатает его.
 *
 * Если за интервал ожидания ничего не пришло, проверяет, жив ли собеседник.
 * Заметив, что он завершился, делает ещё одну попытку чтения, чтобы не потерять
 * сообщение, отправленное перед выходом, и только потом сообщает о потере.
 *
 * @param config    Параметры участника (не NULL).
 * @param output    Приёмник принятых сообщений (не NULL).
 * @param peer_gone Признак «собеседник уже замечен завершившимся» (не NULL, обновляется).
 * @return Действие, которое должна выполнить сессия дальше.
 */
static session_step_t run_peer_turn(const chat_session_config_t *config, FILE *output, bool *peer_gone)
{
    chat_message_t message;
    chat_queue_status_t status = chat_queue_receive(config->incoming_queue, &message, CHAT_RECEIVE_POLL_MS);
    if (status == CHAT_QUEUE_ERROR) {
        return STEP_FINISH_ERROR;
    }
    if (status == CHAT_QUEUE_TIMEOUT) {
        if (*peer_gone) {
            fprintf(output, "\n[система] %s неожиданно завершился\n", config->peer_label);
            return STEP_FINISH_PEER_LOST;
        }
        if (config->is_peer_alive != NULL && !config->is_peer_alive(config->peer_context)) {
            *peer_gone = true;
        }
        return STEP_STAY;
    }
    if (message.kind == CHAT_MESSAGE_QUIT) {
        fprintf(output, "\n[система] %s завершил чат\n", config->peer_label);
        return STEP_FINISH_OK;
    }
    fprintf(output, "[%s] получено от %s: %s\n", config->own_label, config->peer_label, message.text);
    return STEP_SWITCH_TURN;
}

chat_session_result_t chat_session_run(const chat_session_config_t *config, FILE *input, FILE *output)
{
    if (config == NULL || input == NULL || output == NULL) {
        return CHAT_SESSION_ERROR;
    }
    bool own_turn = config->speaks_first;
    bool peer_gone = false;

    for (;;) {
        session_step_t step = own_turn ? run_own_turn(config, input, output)
                                       : run_peer_turn(config, output, &peer_gone);
        fflush(output);
        switch (step) {
        case STEP_STAY:
            break;
        case STEP_SWITCH_TURN:
            own_turn = !own_turn;
            break;
        case STEP_FINISH_OK:
            return CHAT_SESSION_OK;
        case STEP_FINISH_PEER_LOST:
            return CHAT_SESSION_PEER_LOST;
        case STEP_FINISH_ERROR:
            return CHAT_SESSION_ERROR;
        }
    }
}
