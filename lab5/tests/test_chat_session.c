#define _GNU_SOURCE
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "chat_session.h"
#include "test_support.h"

#define QUEUE_NAME_SIZE 64
#define RECEIVE_TIMEOUT_MS 100
#define TEST_WATCHDOG_SECONDS 20
#define LONG_LINE_LENGTH 300

/** Пара очередей, с которыми работает тестируемый участник. */
typedef struct {
    mqd_t incoming; /**< Очередь входящих сообщений. */
    mqd_t outgoing; /**< Очередь исходящих сообщений. */
} test_queues_t;

/**
 * @brief Создаёт очередь с уникальным именем для одного теста.
 * @return Дескриптор очереди (при ошибке тест завершается).
 */
static mqd_t create_test_queue(void)
{
    static int queue_counter = 0;
    char name[QUEUE_NAME_SIZE];
    queue_counter++;
    snprintf(name, sizeof(name), "/chat_session_test_%d_%d", (int)getpid(), queue_counter);
    mqd_t queue = chat_queue_create(name);
    CHECK(queue != (mqd_t)-1);
    return queue;
}

/**
 * @brief Создаёт обе очереди участника.
 * @return Пара очередей.
 */
static test_queues_t create_test_queues(void)
{
    test_queues_t queues = {.incoming = create_test_queue(), .outgoing = create_test_queue()};
    return queues;
}

/**
 * @brief Закрывает обе очереди участника.
 * @param queues Закрываемые очереди (не NULL).
 */
static void close_test_queues(const test_queues_t *queues)
{
    mq_close(queues->incoming);
    mq_close(queues->outgoing);
}

/**
 * @brief Заглушка проверки живости: собеседник всегда считается завершившимся.
 * @param context Не используется.
 * @return Всегда false.
 */
static bool peer_is_always_dead(void *context)
{
    (void)context;
    return false;
}

/**
 * @brief Строит конфигурацию участника для теста.
 * @param queues       Очереди участника (не NULL).
 * @param speaks_first Говорит ли участник первым.
 * @param peer_alive   Проверка живости собеседника или NULL.
 * @return Готовая конфигурация.
 */
static chat_session_config_t make_config(const test_queues_t *queues, bool speaks_first, chat_peer_alive_fn peer_alive)
{
    chat_session_config_t config = {
        .own_label = "own",
        .peer_label = "peer",
        .incoming_queue = queues->incoming,
        .outgoing_queue = queues->outgoing,
        .speaks_first = speaks_first,
        .is_peer_alive = peer_alive,
        .peer_context = NULL,
    };
    return config;
}

/**
 * @brief Выполняет сессию над строкой вместо терминала и собирает вывод.
 * @param config      Конфигурация участника (не NULL).
 * @param input_text  Текст, который «вводит пользователь» (не пустой).
 * @param output_text Куда записать выделенную строку с выводом; освобождает вызывающий.
 * @return Результат сессии.
 */
static chat_session_result_t run_session_on_text(const chat_session_config_t *config, const char *input_text,
                                                 char **output_text)
{
    FILE *input = fmemopen((void *)input_text, strlen(input_text), "r");
    size_t output_size = 0;
    FILE *output = open_memstream(output_text, &output_size);
    CHECK(input != NULL && output != NULL);

    chat_session_result_t result = chat_session_run(config, input, output);
    fclose(input);
    fclose(output);
    return result;
}

/**
 * @brief Достаёт следующее сообщение из очереди для проверки.
 * @param queue Очередь (дескриптор).
 * @return Принятое сообщение (при пустой очереди тест завершается).
 */
static chat_message_t take_message(mqd_t queue)
{
    chat_message_t message;
    CHECK(chat_queue_receive(queue, &message, RECEIVE_TIMEOUT_MS) == CHAT_QUEUE_OK);
    return message;
}

/** Реплика уходит собеседнику, а после неё сессия ждёт ответа и замечает потерю собеседника. */
static void test_session_sends_text_then_waits_for_peer(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, true, peer_is_always_dead);
    char *output = NULL;

    CHECK(run_session_on_text(&config, "привет\n", &output) == CHAT_SESSION_PEER_LOST);
    chat_message_t sent = take_message(queues.outgoing);
    CHECK(sent.kind == CHAT_MESSAGE_TEXT);
    CHECK(strcmp(sent.text, "привет") == 0);
    CHECK(strstr(output, "неожиданно завершился") != NULL);
    free(output);
    close_test_queues(&queues);
}

/** Команда /exit отправляет собеседнику сообщение о выходе и завершает сессию штатно. */
static void test_session_exit_command_notifies_peer(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, true, NULL);
    char *output = NULL;

    CHECK(run_session_on_text(&config, "/exit\n", &output) == CHAT_SESSION_OK);
    CHECK(take_message(queues.outgoing).kind == CHAT_MESSAGE_QUIT);
    free(output);
    close_test_queues(&queues);
}

/** Пустые строки пропускаются, а конец ввода работает как выход из чата. */
static void test_session_skips_empty_lines_and_quits_on_eof(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, true, NULL);
    char *output = NULL;

    CHECK(run_session_on_text(&config, "\n\n", &output) == CHAT_SESSION_OK);
    CHECK(take_message(queues.outgoing).kind == CHAT_MESSAGE_QUIT);
    free(output);
    close_test_queues(&queues);
}

/** Слишком длинная строка отклоняется целиком и не попадает в следующую реплику. */
static void test_session_rejects_too_long_line(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, true, NULL);
    char input_text[LONG_LINE_LENGTH + 16];
    memset(input_text, 'a', LONG_LINE_LENGTH);
    snprintf(input_text + LONG_LINE_LENGTH, sizeof(input_text) - LONG_LINE_LENGTH, "\n/exit\n");
    char *output = NULL;

    CHECK(run_session_on_text(&config, input_text, &output) == CHAT_SESSION_OK);
    CHECK(strstr(output, "слишком длинное") != NULL);
    CHECK(take_message(queues.outgoing).kind == CHAT_MESSAGE_QUIT);
    free(output);
    close_test_queues(&queues);
}

/** Сообщение собеседника печатается, после чего ход переходит к участнику. */
static void test_session_prints_peer_message_and_takes_turn(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, false, NULL);
    chat_message_t incoming;
    char *output = NULL;
    CHECK(chat_message_init(&incoming, CHAT_MESSAGE_TEXT, "здравствуй") == 0);
    CHECK(chat_queue_send(queues.incoming, &incoming) == CHAT_QUEUE_OK);

    CHECK(run_session_on_text(&config, "/exit\n", &output) == CHAT_SESSION_OK);
    CHECK(strstr(output, "здравствуй") != NULL);
    free(output);
    close_test_queues(&queues);
}

/** Сообщение о выходе собеседника завершает сессию штатно. */
static void test_session_finishes_when_peer_quits(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, false, NULL);
    chat_message_t quit;
    char *output = NULL;
    CHECK(chat_message_init(&quit, CHAT_MESSAGE_QUIT, "") == 0);
    CHECK(chat_queue_send(queues.incoming, &quit) == CHAT_QUEUE_OK);

    CHECK(run_session_on_text(&config, "x\n", &output) == CHAT_SESSION_OK);
    CHECK(strstr(output, "завершил чат") != NULL);
    free(output);
    close_test_queues(&queues);
}

/** Если собеседник пропал и сообщений нет, сессия сообщает о потере собеседника. */
static void test_session_detects_lost_peer(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, false, peer_is_always_dead);
    char *output = NULL;

    CHECK(run_session_on_text(&config, "x\n", &output) == CHAT_SESSION_PEER_LOST);
    free(output);
    close_test_queues(&queues);
}

/** Сообщение, отправленное перед выходом собеседника, не теряется. */
static void test_session_delivers_last_message_of_dead_peer(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, false, peer_is_always_dead);
    chat_message_t last_words;
    char *output = NULL;
    CHECK(chat_message_init(&last_words, CHAT_MESSAGE_TEXT, "прощай") == 0);
    CHECK(chat_queue_send(queues.incoming, &last_words) == CHAT_QUEUE_OK);

    CHECK(run_session_on_text(&config, "/exit\n", &output) == CHAT_SESSION_OK);
    CHECK(strstr(output, "прощай") != NULL);
    free(output);
    close_test_queues(&queues);
}

/** Неверные аргументы дают CHAT_SESSION_ERROR. */
static void test_session_rejects_invalid_arguments(void)
{
    test_queues_t queues = create_test_queues();
    chat_session_config_t config = make_config(&queues, true, NULL);
    CHECK(chat_session_run(NULL, stdin, stdout) == CHAT_SESSION_ERROR);
    CHECK(chat_session_run(&config, NULL, stdout) == CHAT_SESSION_ERROR);
    CHECK(chat_session_run(&config, stdin, NULL) == CHAT_SESSION_ERROR);
    close_test_queues(&queues);
}

/**
 * @brief Выполняет сторону потомка в тесте диалога двух процессов.
 * @param parent_to_child Очередь «родитель -> потомок».
 * @param child_to_parent Очередь «потомок -> родитель».
 * @return Код выхода процесса: 0 при штатном завершении чата.
 */
static int run_child_side(mqd_t parent_to_child, mqd_t child_to_parent)
{
    test_queues_t queues = {.incoming = parent_to_child, .outgoing = child_to_parent};
    chat_session_config_t config = make_config(&queues, false, NULL);
    char reply[] = "ответ\n";
    FILE *input = fmemopen(reply, strlen(reply), "r");
    FILE *output = fopen("/dev/null", "w");
    if (input == NULL || output == NULL) {
        return 2;
    }
    return chat_session_run(&config, input, output) == CHAT_SESSION_OK ? 0 : 1;
}

/** Два настоящих процесса обмениваются репликами через две очереди и корректно завершают чат. */
static void test_two_processes_exchange_messages(void)
{
    mqd_t parent_to_child = create_test_queue();
    mqd_t child_to_parent = create_test_queue();

    pid_t child_pid = fork();
    CHECK(child_pid != -1);
    if (child_pid == 0) {
        _exit(run_child_side(parent_to_child, child_to_parent));
    }

    test_queues_t queues = {.incoming = child_to_parent, .outgoing = parent_to_child};
    chat_session_config_t config = make_config(&queues, true, NULL);
    char *output = NULL;
    CHECK(run_session_on_text(&config, "вопрос\nконец\n", &output) == CHAT_SESSION_OK);
    CHECK(strstr(output, "ответ") != NULL);
    free(output);

    int status = 0;
    CHECK(waitpid(child_pid, &status, 0) == child_pid);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    close_test_queues(&queues);
}

/**
 * @brief Запускает все тесты сессии чата; сторожевой таймер прерывает зависший тест.
 * @return 0, если все тесты прошли (при провале процесс завершается раньше).
 */
int main(void)
{
    alarm(TEST_WATCHDOG_SECONDS);
    RUN_TEST(test_session_sends_text_then_waits_for_peer);
    RUN_TEST(test_session_exit_command_notifies_peer);
    RUN_TEST(test_session_skips_empty_lines_and_quits_on_eof);
    RUN_TEST(test_session_rejects_too_long_line);
    RUN_TEST(test_session_prints_peer_message_and_takes_turn);
    RUN_TEST(test_session_finishes_when_peer_quits);
    RUN_TEST(test_session_detects_lost_peer);
    RUN_TEST(test_session_delivers_last_message_of_dead_peer);
    RUN_TEST(test_session_rejects_invalid_arguments);
    RUN_TEST(test_two_processes_exchange_messages);
    return 0;
}
