#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "chat_queue.h"
#include "test_support.h"

#define QUEUE_NAME_SIZE 64
#define SHORT_TIMEOUT_MS 50

/**
 * @brief Создаёт очередь с уникальным именем для одного теста.
 * @return Дескриптор очереди (при ошибке тест завершается).
 */
static mqd_t create_test_queue(void)
{
    static int queue_counter = 0;
    char name[QUEUE_NAME_SIZE];
    queue_counter++;
    snprintf(name, sizeof(name), "/chat_test_%d_%d", (int)getpid(), queue_counter);
    mqd_t queue = chat_queue_create(name);
    CHECK(queue != (mqd_t)-1);
    return queue;
}

/** Короткий текст помещается в сообщение и сохраняется без изменений. */
static void test_message_init_accepts_text_below_limit(void)
{
    char text[CHAT_MAX_TEXT_LENGTH];
    memset(text, 'a', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';

    chat_message_t message;
    CHECK(chat_message_init(&message, CHAT_MESSAGE_TEXT, text) == 0);
    CHECK(message.kind == CHAT_MESSAGE_TEXT);
    CHECK(strcmp(message.text, text) == 0);
}

/** Текст длиной ровно CHAT_MAX_TEXT_LENGTH не помещается вместе с нулём. */
static void test_message_init_rejects_text_at_limit(void)
{
    char text[CHAT_MAX_TEXT_LENGTH + 1];
    memset(text, 'a', CHAT_MAX_TEXT_LENGTH);
    text[CHAT_MAX_TEXT_LENGTH] = '\0';

    chat_message_t message;
    CHECK(chat_message_init(&message, CHAT_MESSAGE_TEXT, text) == -1);
}

/** NULL вместо сообщения или текста отклоняется. */
static void test_message_init_rejects_null_arguments(void)
{
    chat_message_t message;
    CHECK(chat_message_init(NULL, CHAT_MESSAGE_TEXT, "text") == -1);
    CHECK(chat_message_init(&message, CHAT_MESSAGE_TEXT, NULL) == -1);
}

/** Имя без начальной косой черты некорректно, очередь не создаётся. */
static void test_queue_create_rejects_invalid_name(void)
{
    CHECK(chat_queue_create("name_without_slash") == (mqd_t)-1);
}

/** Отправленное сообщение приходит целиком и без искажений. */
static void test_queue_delivers_sent_message(void)
{
    mqd_t queue = create_test_queue();
    chat_message_t sent;
    chat_message_t received;
    CHECK(chat_message_init(&sent, CHAT_MESSAGE_TEXT, "привет") == 0);

    CHECK(chat_queue_send(queue, &sent) == CHAT_QUEUE_OK);
    CHECK(chat_queue_receive(queue, &received, SHORT_TIMEOUT_MS) == CHAT_QUEUE_OK);
    CHECK(received.kind == CHAT_MESSAGE_TEXT);
    CHECK(strcmp(received.text, "привет") == 0);
    mq_close(queue);
}

/** Сообщения приходят в том порядке, в котором были отправлены. */
static void test_queue_keeps_message_order(void)
{
    mqd_t queue = create_test_queue();
    chat_message_t first;
    chat_message_t second;
    chat_message_t received;
    CHECK(chat_message_init(&first, CHAT_MESSAGE_TEXT, "первое") == 0);
    CHECK(chat_message_init(&second, CHAT_MESSAGE_QUIT, "") == 0);

    CHECK(chat_queue_send(queue, &first) == CHAT_QUEUE_OK);
    CHECK(chat_queue_send(queue, &second) == CHAT_QUEUE_OK);
    CHECK(chat_queue_receive(queue, &received, SHORT_TIMEOUT_MS) == CHAT_QUEUE_OK);
    CHECK(strcmp(received.text, "первое") == 0);
    CHECK(chat_queue_receive(queue, &received, SHORT_TIMEOUT_MS) == CHAT_QUEUE_OK);
    CHECK(received.kind == CHAT_MESSAGE_QUIT);
    mq_close(queue);
}

/** Приём из пустой очереди завершается по таймауту, а не ошибкой. */
static void test_queue_receive_times_out_when_empty(void)
{
    mqd_t queue = create_test_queue();
    chat_message_t received;
    CHECK(chat_queue_receive(queue, &received, SHORT_TIMEOUT_MS) == CHAT_QUEUE_TIMEOUT);
    CHECK(chat_queue_receive(queue, &received, 0) == CHAT_QUEUE_TIMEOUT);
    mq_close(queue);
}

/** Неверные аргументы отправки и приёма дают CHAT_QUEUE_ERROR. */
static void test_queue_rejects_invalid_arguments(void)
{
    mqd_t queue = create_test_queue();
    chat_message_t message;
    CHECK(chat_queue_send(queue, NULL) == CHAT_QUEUE_ERROR);
    CHECK(chat_queue_receive(queue, NULL, SHORT_TIMEOUT_MS) == CHAT_QUEUE_ERROR);
    CHECK(chat_queue_receive(queue, &message, -1) == CHAT_QUEUE_ERROR);
    mq_close(queue);
}

/** Операции с закрытым дескриптором возвращают ошибку. */
static void test_queue_reports_error_for_closed_descriptor(void)
{
    mqd_t queue = create_test_queue();
    chat_message_t message;
    CHECK(chat_message_init(&message, CHAT_MESSAGE_TEXT, "x") == 0);
    mq_close(queue);
    CHECK(chat_queue_send(queue, &message) == CHAT_QUEUE_ERROR);
    CHECK(chat_queue_receive(queue, &message, SHORT_TIMEOUT_MS) == CHAT_QUEUE_ERROR);
}

/**
 * @brief Запускает все тесты обёртки очереди.
 * @return 0, если все тесты прошли (при провале процесс завершается раньше).
 */
int main(void)
{
    RUN_TEST(test_message_init_accepts_text_below_limit);
    RUN_TEST(test_message_init_rejects_text_at_limit);
    RUN_TEST(test_message_init_rejects_null_arguments);
    RUN_TEST(test_queue_create_rejects_invalid_name);
    RUN_TEST(test_queue_delivers_sent_message);
    RUN_TEST(test_queue_keeps_message_order);
    RUN_TEST(test_queue_receive_times_out_when_empty);
    RUN_TEST(test_queue_rejects_invalid_arguments);
    RUN_TEST(test_queue_reports_error_for_closed_descriptor);
    return 0;
}
