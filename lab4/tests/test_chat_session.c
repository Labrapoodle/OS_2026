#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "chat_pipe.h"
#include "chat_session.h"
#include "test_support.h"

/** Набор каналов и вывода для проверки одной сессии. */
typedef struct {
    /** Имитация клавиатуры. */
    int input[2];
    /** Сообщения собеседника. */
    int incoming[2];
    /** Сообщения, отправленные сессией. */
    int outgoing[2];
    /** Перехваченный вывод сессии. */
    FILE *output;
    /** Накопленный вывод (заполняется после fflush). */
    char *output_text;
    size_t output_size;
} session_fixture;

/**
 * @brief Записывает строку в дескриптор целиком.
 * @param fd   Дескриптор для записи.
 * @param text Строка.
 */
static void write_text(int fd, const char *text)
{
    size_t size = strlen(text);
    CHECK(write(fd, text, size) == (ssize_t)size);
}

/**
 * @brief Создаёт каналы и заранее заполняет ввод и сообщения собеседника.
 * @param fixture       Набор для инициализации.
 * @param typed_text    Текст, «набранный» пользователем.
 * @param incoming_text Текст, «присланный» собеседником.
 */
static void fixture_open(session_fixture *fixture, const char *typed_text, const char *incoming_text)
{
    CHECK(pipe(fixture->input) == 0);
    CHECK(pipe(fixture->incoming) == 0);
    CHECK(pipe(fixture->outgoing) == 0);
    fixture->output = open_memstream(&fixture->output_text, &fixture->output_size);
    CHECK(fixture->output != NULL);
    CHECK(fixture->output != NULL);
    write_text(fixture->input[1], typed_text);
    write_text(fixture->incoming[1], incoming_text);
    close(fixture->input[1]);
    close(fixture->incoming[1]);
}

/**
 * @brief Запускает сессию с именами child/parent на подготовленных каналах.
 * @param fixture      Набор каналов.
 * @param speaks_first Ходит ли участник первым.
 * @return Результат chat_session_run.
 */
static int fixture_run(session_fixture *fixture, bool speaks_first)
{
    chat_session session = {
        fixture->input[0], fixture->incoming[0], fixture->outgoing[1], fixture->output, "child", "parent",
    };
    return chat_session_run(&session, speaks_first);
}

/**
 * @brief Читает следующее отправленное сессией сообщение.
 * @param fixture  Набор каналов.
 * @param buffer   Буфер для текста.
 * @param capacity Размер буфера.
 * @return Статус чтения (CLOSED, если больше сообщений нет).
 */
static chat_receive_status fixture_read_sent(session_fixture *fixture, char *buffer, size_t capacity)
{
    if (fixture->outgoing[1] >= 0) {
        close(fixture->outgoing[1]);
        fixture->outgoing[1] = -1;
    }
    return chat_message_receive(fixture->outgoing[0], buffer, capacity);
}

/**
 * @brief Возвращает весь вывод сессии, накопленный к текущему моменту.
 * @param fixture Набор каналов.
 * @return Строка с выводом; действительна до следующей записи в вывод.
 */
static const char *fixture_output(session_fixture *fixture)
{
    CHECK(fflush(fixture->output) == 0);
    return fixture->output_text;
}

/**
 * @brief Закрывает всё, что осталось открытым в наборе.
 * @param fixture Набор каналов.
 */
static void fixture_close(session_fixture *fixture)
{
    close(fixture->input[0]);
    close(fixture->incoming[0]);
    if (fixture->outgoing[0] >= 0) {
        close(fixture->outgoing[0]);
    }
    if (fixture->outgoing[1] >= 0) {
        close(fixture->outgoing[1]);
    }
    fclose(fixture->output);
    free(fixture->output_text);
}

/** @brief Проверяет полный обмен: приём, ответ, приём, выход по /quit. */
static void test_session_exchanges_messages(void)
{
    session_fixture fixture;
    char buffer[1024];

    fixture_open(&fixture, "reply\n/quit\n", "hello\nbye\n");
    CHECK(fixture_run(&fixture, false) == 0);

    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "reply") == 0);
    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_CLOSED);

    const char *output = fixture_output(&fixture);
    CHECK(strstr(output, "parent: hello\n") != NULL);
    CHECK(strstr(output, "parent: bye\n") != NULL);
    fixture_close(&fixture);
}

/** @brief Проверяет, что первый участник отправляет до приёма и видит выход. */
static void test_session_speaks_first_and_detects_closed_peer(void)
{
    session_fixture fixture;
    char buffer[1024];

    fixture_open(&fixture, "hi\n", "");
    CHECK(fixture_run(&fixture, true) == 0);

    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "hi") == 0);

    const char *output = fixture_output(&fixture);
    CHECK(strstr(output, "[parent покинул чат]") != NULL);
    fixture_close(&fixture);
}

/** @brief Проверяет завершение по концу ввода без отправки сообщений. */
static void test_session_stops_on_end_of_input(void)
{
    session_fixture fixture;
    char buffer[1024];

    fixture_open(&fixture, "", "");
    CHECK(fixture_run(&fixture, true) == 0);
    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_CLOSED);
    fixture_close(&fixture);
}

/** @brief Проверяет, что пустые строки не отправляются собеседнику. */
static void test_session_skips_empty_lines(void)
{
    session_fixture fixture;
    char buffer[1024];

    fixture_open(&fixture, "\n\nhi\n", "");
    CHECK(fixture_run(&fixture, true) == 0);

    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_MESSAGE);
    CHECK(strcmp(buffer, "hi") == 0);
    CHECK(fixture_read_sent(&fixture, buffer, sizeof buffer) == CHAT_RECEIVE_CLOSED);
    fixture_close(&fixture);
}

/** @brief Проверяет ошибку, если собеседник закрыл канал до отправки. */
static void test_session_fails_when_peer_cannot_receive(void)
{
    session_fixture fixture;

    fixture_open(&fixture, "hi\n", "");
    close(fixture.outgoing[0]);
    fixture.outgoing[0] = -1;
    CHECK(fixture_run(&fixture, true) == -1);

    const char *output = fixture_output(&fixture);
    CHECK(strstr(output, "сообщение не отправлено") != NULL);
    fixture_close(&fixture);
}

/**
 * @brief Запускает все тесты модуля chat_session.
 * @return 0, если все проверки прошли (иначе процесс завершается раньше).
 */
int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    RUN_TEST(test_session_exchanges_messages);
    RUN_TEST(test_session_speaks_first_and_detects_closed_peer);
    RUN_TEST(test_session_stops_on_end_of_input);
    RUN_TEST(test_session_skips_empty_lines);
    RUN_TEST(test_session_fails_when_peer_cannot_receive);
    return 0;
}
