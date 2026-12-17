#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "chat_pipe.h"
#include "test_support.h"

/**
 * @brief Записывает в дескриптор «сырые» байты без обрамления.
 * @param fd   Дескриптор для записи.
 * @param text Строка, которая будет записана целиком.
 */
static void write_raw(int fd, const char *text)
{
    size_t size = strlen(text);
    CHECK(write(fd, text, size) == (ssize_t)size);
}

/** @brief Проверяет, что оба канала созданы и передают сообщения. */
static void test_pipes_create_opens_working_channels(void)
{
    chat_pipes pipes;
    char buffer[CHAT_MESSAGE_MAX_LENGTH + 1];

    CHECK(chat_pipes_create(&pipes) == 0);
    CHECK(chat_message_send(pipes.parent_to_child[1], "ping") == 0);
    CHECK(chat_message_send(pipes.child_to_parent[1], "pong") == 0);

    CHECK(chat_message_receive(pipes.parent_to_child[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "ping") == 0);
    CHECK(chat_message_receive(pipes.child_to_parent[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "pong") == 0);

    close(pipes.parent_to_child[0]);
    close(pipes.parent_to_child[1]);
    close(pipes.child_to_parent[0]);
    close(pipes.child_to_parent[1]);
}

/** @brief Проверяет, что создание каналов с NULL завершается ошибкой EINVAL. */
static void test_pipes_create_rejects_null(void)
{
    errno = 0;
    CHECK(chat_pipes_create(NULL) == -1);
    CHECK(errno == EINVAL);
}

/** @brief Проверяет порядок и целостность нескольких сообщений подряд. */
static void test_messages_keep_order(void)
{
    int channel[2];
    char buffer[CHAT_MESSAGE_MAX_LENGTH + 1];

    CHECK(pipe(channel) == 0);
    CHECK(chat_message_send(channel[1], "first") == 0);
    CHECK(chat_message_send(channel[1], "second") == 0);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "first") == 0);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "second") == 0);
    close(channel[0]);
    close(channel[1]);
}

/** @brief Проверяет, что пустое сообщение не принимается за закрытый канал. */
static void test_empty_message_is_not_closed_channel(void)
{
    int channel[2];
    char buffer[CHAT_MESSAGE_MAX_LENGTH + 1] = "garbage";

    CHECK(pipe(channel) == 0);
    CHECK(chat_message_send(channel[1], "") == 0);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(buffer[0] == '\0');
    close(channel[0]);
    close(channel[1]);
}

/** @brief Проверяет статус CLOSED после закрытия записывающего конца. */
static void test_receive_reports_closed_channel(void)
{
    int channel[2];
    char buffer[CHAT_MESSAGE_MAX_LENGTH + 1];

    CHECK(pipe(channel) == 0);
    close(channel[1]);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_CLOSED);
    close(channel[0]);
}

/** @brief Проверяет отказ при отправке слишком длинного сообщения. */
static void test_send_rejects_too_long_message(void)
{
    int channel[2];
    char text[CHAT_MESSAGE_MAX_LENGTH + 2];

    CHECK(pipe(channel) == 0);
    memset(text, 'a', CHAT_MESSAGE_MAX_LENGTH + 1);
    text[CHAT_MESSAGE_MAX_LENGTH + 1] = '\0';
    errno = 0;
    CHECK(chat_message_send(channel[1], text) == -1);
    CHECK(errno == EMSGSIZE);

    text[CHAT_MESSAGE_MAX_LENGTH] = '\0';
    CHECK(chat_message_send(channel[1], text) == 0);
    close(channel[0]);
    close(channel[1]);
}

/** @brief Проверяет отказ при NULL и при переводе строки внутри текста. */
static void test_send_rejects_invalid_text(void)
{
    int channel[2];

    CHECK(pipe(channel) == 0);
    errno = 0;
    CHECK(chat_message_send(channel[1], NULL) == -1);
    CHECK(errno == EINVAL);
    errno = 0;
    CHECK(chat_message_send(channel[1], "two\nlines") == -1);
    CHECK(errno == EINVAL);
    close(channel[0]);
    close(channel[1]);
}

/** @brief Проверяет ошибку EPIPE при записи в канал без читателя. */
static void test_send_fails_without_reader(void)
{
    int channel[2];

    CHECK(pipe(channel) == 0);
    close(channel[0]);
    errno = 0;
    CHECK(chat_message_send(channel[1], "hello") == -1);
    CHECK(errno == EPIPE);
    close(channel[1]);
}

/** @brief Проверяет усечение длинной строки с потреблением её остатка. */
static void test_receive_truncates_long_line(void)
{
    int channel[2];
    char buffer[4];

    CHECK(pipe(channel) == 0);
    write_raw(channel[1], "abcdefgh\n");
    CHECK(chat_message_send(channel[1], "next") == 0);

    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "abc") == 0);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "nex") == 0);
    close(channel[0]);
    close(channel[1]);
}

/** @brief Проверяет, что последняя строка без '\n' читается как сообщение. */
static void test_receive_accepts_last_line_without_newline(void)
{
    int channel[2];
    char buffer[CHAT_MESSAGE_MAX_LENGTH + 1];

    CHECK(pipe(channel) == 0);
    write_raw(channel[1], "tail");
    close(channel[1]);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "tail") == 0);
    CHECK(chat_message_receive(channel[0], buffer, sizeof buffer) == CHAT_RECEIVE_CLOSED);
    close(channel[0]);
}

/** @brief Проверяет ошибку при нулевом размере буфера и NULL-буфере. */
static void test_receive_rejects_invalid_buffer(void)
{
    int channel[2];
    char buffer[1];

    CHECK(pipe(channel) == 0);
    errno = 0;
    CHECK(chat_message_receive(channel[0], buffer, 0) == CHAT_RECEIVE_ERROR);
    CHECK(errno == EINVAL);
    errno = 0;
    CHECK(chat_message_receive(channel[0], NULL, 10) == CHAT_RECEIVE_ERROR);
    CHECK(errno == EINVAL);
    close(channel[0]);
    close(channel[1]);
}

/**
 * @brief Запускает все тесты модуля chat_pipe.
 * @return 0, если все проверки прошли (иначе процесс завершается раньше).
 */
int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    RUN_TEST(test_pipes_create_opens_working_channels);
    RUN_TEST(test_pipes_create_rejects_null);
    RUN_TEST(test_messages_keep_order);
    RUN_TEST(test_empty_message_is_not_closed_channel);
    RUN_TEST(test_receive_reports_closed_channel);
    RUN_TEST(test_send_rejects_too_long_message);
    RUN_TEST(test_send_rejects_invalid_text);
    RUN_TEST(test_send_fails_without_reader);
    RUN_TEST(test_receive_truncates_long_line);
    RUN_TEST(test_receive_accepts_last_line_without_newline);
    RUN_TEST(test_receive_rejects_invalid_buffer);
    return 0;
}
