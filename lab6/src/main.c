#include "chat_session.h"
#include "shm_chat.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/** @brief Имя сегмента разделяемой памяти по умолчанию. */
#define DEFAULT_SHM_NAME "/os_lab6_chat_shm"

/** @brief Аргументы фонового потока приёма сообщений. */
typedef struct {
    shm_chat_handle_t *handle; /**< Дескриптор разделяемой памяти. */
    chat_role_t receiver;      /**< Роль получателя в этом процессе. */
} receiver_args_t;

/** @brief Глобальный указатель для обработчика сигналов SIGINT/SIGTERM. */
static shm_chat_handle_t *g_active_handle = NULL;

/**
 * @brief Обработчик сигналов завершения для корректного пробуждения ожидающих процессов.
 * @param signum Номер полученного сигнала.
 */
static void handle_signal(int signum) {
    (void)signum;
    if (g_active_handle != NULL) {
        (void)shm_chat_request_stop(g_active_handle);
    }
}

/**
 * @brief Точка входа потока приёма сообщений из разделяемой памяти.
 * @param arg Указатель на структуру receiver_args_t.
 * @return NULL после завершения цикла приёма.
 */
static void *receiver_thread_entry(void *arg) {
    receiver_args_t *ctx = (receiver_args_t *)arg;
    if (ctx == NULL || ctx->handle == NULL) {
        return NULL;
    }
    (void)chat_receive_loop(ctx->handle, ctx->receiver, stdout);
    return NULL;
}

/**
 * @brief Определяет роль отправителя и полезный текст по введённой строке.
 * @param default_role Роль процесса по умолчанию (если префикс не указан).
 * @param line Исходная строка ввода.
 * @param out_role Выходная роль отправителя.
 * @param out_payload Указатель на начало текста сообщения внутри line.
 * @return true, если строку следует обработать, false для пустой строки.
 */
static bool parse_role_prefix(chat_role_t default_role, char *line, chat_role_t *out_role,
                             char **out_payload) {
    size_t len = strlen(line);
    while (len > 0U && (line[len - 1U] == '\n' || line[len - 1U] == '\r')) {
        line[len - 1U] = '\0';
        len -= 1U;
    }
    if (len == 0U) {
        return false;
    }

    if (strncmp(line, "p:", 2) == 0 && (line[2] == ' ' || line[2] == '\t')) {
        *out_role = CHAT_ROLE_PARENT;
        *out_payload = line + 3;
        return true;
    }
    if (strncmp(line, "c:", 2) == 0 && (line[2] == ' ' || line[2] == '\t')) {
        *out_role = CHAT_ROLE_CHILD;
        *out_payload = line + 3;
        return true;
    }

    *out_role = default_role;
    *out_payload = line;
    return true;
}

/**
 * @brief Запускает интерактивный цикл отправки и приёма сообщений для заданной роли.
 * @param handle Дескриптор разделяемой памяти.
 * @param my_role Роль текущего процесса.
 * @return 0 при штальном завершении, 1 при ошибке.
 */
static int run_terminal_chat(shm_chat_handle_t *handle, chat_role_t my_role) {
    receiver_args_t rx_args = {
        .handle = handle,
        .receiver = my_role,
    };

    pthread_t rx_thread;
    if (pthread_create(&rx_thread, NULL, receiver_thread_entry, &rx_args) != 0) {
        perror("pthread_create");
        (void)shm_chat_request_stop(handle);
        return 1;
    }

    char input_buf[SHM_CHAT_MSG_MAX + 32U];
    int exit_code = 0;

    while (true) {
        bool stopped = false;
        if (shm_chat_is_stopped(handle, &stopped) == 0 && stopped) {
            break;
        }

        if (fgets(input_buf, sizeof(input_buf), stdin) == NULL) {
            if (feof(stdin)) {
                (void)shm_chat_request_stop(handle);
            } else if (errno != EINTR) {
                perror("fgets");
                (void)shm_chat_request_stop(handle);
                exit_code = 1;
            }
            break;
        }

        chat_role_t sender = my_role;
        char *payload = NULL;
        if (!parse_role_prefix(my_role, input_buf, &sender, &payload)) {
            continue;
        }

        input_action_t action = chat_handle_input_line(handle, sender, payload);
        if (action == INPUT_ACTION_QUIT) {
            break;
        }
        if (action == INPUT_ACTION_ERROR) {
            if (errno == ENOSPC) {
                fprintf(stderr, "Очередь сообщений переполнена, повторите попытку.\n");
            } else if (errno == EMSGSIZE) {
                fprintf(stderr, "Сообщение слишком длинное (макс. %u символов).\n",
                        SHM_CHAT_MSG_MAX);
            } else if (errno != EPIPE) {
                perror("chat_handle_input_line");
                exit_code = 1;
                break;
            }
        }
    }

    (void)pthread_join(rx_thread, NULL);
    return exit_code;
}

/**
 * @brief Точка входа приложения чата на базе разделяемой памяти и семафоров.
 * @param argc Количество аргументов командной строки.
 * @param argv Массив аргументов командной строки.
 * @return Код возврата процесса (0 при успехе).
 */
int main(int argc, char **argv) {
    const char *shm_name = DEFAULT_SHM_NAME;
    if (argc > 2) {
        fprintf(stderr, "Использование: %s [/имя_shm]\n", argv[0]);
        return 1;
    }
    if (argc == 2) {
        shm_name = argv[1];
    }

    shm_chat_handle_t parent_handle;
    if (shm_chat_create(&parent_handle, shm_name) != 0) {
        perror("shm_chat_create");
        return 1;
    }
    g_active_handle = &parent_handle;

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    (void)sigaction(SIGINT, &sa, NULL);
    (void)sigaction(SIGTERM, &sa, NULL);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        (void)shm_chat_close(&parent_handle);
        return 1;
    }

    if (pid == 0) {
        /* Дочерний процесс: открываем существующий сегмент shm. */
        (void)shm_chat_close(&parent_handle);
        g_active_handle = NULL;

        shm_chat_handle_t child_handle;
        if (shm_chat_open(&child_handle, shm_name) != 0) {
            perror("shm_chat_open (child)");
            return 1;
        }
        g_active_handle = &child_handle;

        int child_rc = run_terminal_chat(&child_handle, CHAT_ROLE_CHILD);
        (void)shm_chat_close(&child_handle);
        return child_rc;
    }

    /* Родительский процесс. */
    printf("Чат запущен (PID родителя: %d, PID потомка: %d).\n", (int)getpid(), (int)pid);
    printf("Подсказка: 'p: текст' — от родителя, 'c: текст' — от потомка, '/quit' — выход.\n");
    fflush(stdout);

    int parent_rc = run_terminal_chat(&parent_handle, CHAT_ROLE_PARENT);

    int status = 0;
    (void)waitpid(pid, &status, 0);

    if (shm_chat_close(&parent_handle) != 0) {
        perror("shm_chat_close");
        return 1;
    }

    if (parent_rc != 0) {
        return parent_rc;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        return WEXITSTATUS(status);
    }
    return 0;
}