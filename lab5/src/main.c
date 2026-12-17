#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "chat_queue.h"
#include "chat_session.h"

#define QUEUE_NAME_SIZE 64

/** Состояние дочернего процесса, наблюдаемое родителем. */
typedef struct {
    /** Идентификатор дочернего процесса. */
    pid_t pid;
    /** true, если потомок уже завершился и был подобран waitpid. */
    bool exited;
} child_state_t;

/**
 * @brief Проверяет, работает ли дочерний процесс (используется родителем).
 * @param context Указатель на child_state_t.
 * @return true, если потомок ещё работает.
 */
static bool is_child_alive(void *context)
{
    child_state_t *child = context;
    if (child->exited) {
        return false;
    }
    if (waitpid(child->pid, NULL, WNOHANG) == 0) {
        return true;
    }
    child->exited = true;
    return false;
}

/**
 * @brief Проверяет, жив ли родитель (используется потомком): при его смерти
 *        потомка усыновляет другой процесс, и getppid() меняется.
 * @param context Указатель на pid_t исходного родителя.
 * @return true, если родитель прежний.
 */
// cppcheck-suppress constParameterCallback
static bool is_parent_alive(void *context)
{
    const pid_t *original_parent_pid = context;
    return getppid() == *original_parent_pid;
}

/**
 * @brief Преобразует результат сессии в код возврата процесса.
 * @param result Результат chat_session_run.
 * @return EXIT_SUCCESS при штатном завершении, иначе EXIT_FAILURE.
 */
static int to_exit_code(chat_session_result_t result)
{
    return result == CHAT_SESSION_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * @brief Выполняет чат в дочернем процессе.
 * @param parent_to_child Очередь «родитель -> потомок».
 * @param child_to_parent Очередь «потомок -> родитель».
 * @param parent_pid      Идентификатор родителя для проверки его живости.
 * @return Код возврата процесса.
 */
static int run_child(mqd_t parent_to_child, mqd_t child_to_parent, pid_t parent_pid)
{
    pid_t parent_pid_copy = parent_pid;
    chat_session_config_t config = {
        .own_label = "child",
        .peer_label = "parent",
        .incoming_queue = parent_to_child,
        .outgoing_queue = child_to_parent,
        .speaks_first = false,
        .is_peer_alive = is_parent_alive,
        .peer_context = &parent_pid_copy,
    };
    return to_exit_code(chat_session_run(&config, stdin, stdout));
}

/**
 * @brief Выполняет чат в родительском процессе и дожидается потомка.
 * @param parent_to_child Очередь «родитель -> потомок».
 * @param child_to_parent Очередь «потомок -> родитель».
 * @param child_pid       Идентификатор дочернего процесса.
 * @return Код возврата процесса.
 */
static int run_parent(mqd_t parent_to_child, mqd_t child_to_parent, pid_t child_pid)
{
    child_state_t child = {.pid = child_pid, .exited = false};
    chat_session_config_t config = {
        .own_label = "parent",
        .peer_label = "child",
        .incoming_queue = child_to_parent,
        .outgoing_queue = parent_to_child,
        .speaks_first = true,
        .is_peer_alive = is_child_alive,
        .peer_context = &child,
    };
    int exit_code = to_exit_code(chat_session_run(&config, stdin, stdout));
    if (!child.exited) {
        waitpid(child_pid, NULL, 0);
    }
    return exit_code;
}

/**
 * @brief Точка входа: создаёт две очереди, порождает потомка и запускает чат.
 * @return EXIT_SUCCESS при штатном завершении, EXIT_FAILURE при ошибке.
 */
int main(void)
{
    /* stdin общий у родителя и потомка: без буфера каждый забирает ровно одну строку. */
    setvbuf(stdin, NULL, _IONBF, 0);

    char parent_to_child_name[QUEUE_NAME_SIZE];
    char child_to_parent_name[QUEUE_NAME_SIZE];
    snprintf(parent_to_child_name, sizeof(parent_to_child_name), "/chat_parent_to_child_%d", (int)getpid());
    snprintf(child_to_parent_name, sizeof(child_to_parent_name), "/chat_child_to_parent_%d", (int)getpid());

    mqd_t parent_to_child = chat_queue_create(parent_to_child_name);
    if (parent_to_child == (mqd_t)-1) {
        perror("не удалось создать очередь родитель -> потомок");
        return EXIT_FAILURE;
    }
    mqd_t child_to_parent = chat_queue_create(child_to_parent_name);
    if (child_to_parent == (mqd_t)-1) {
        perror("не удалось создать очередь потомок -> родитель");
        mq_close(parent_to_child);
        return EXIT_FAILURE;
    }

    pid_t parent_pid = getpid();
    printf("Чат: родитель (pid %d) и потомок. Говорите по очереди, выход - %s\n", (int)parent_pid, CHAT_EXIT_COMMAND);
    fflush(stdout);

    pid_t child_pid = fork();
    if (child_pid == -1) {
        perror("fork");
        mq_close(parent_to_child);
        mq_close(child_to_parent);
        return EXIT_FAILURE;
    }

    int exit_code = (child_pid == 0) ? run_child(parent_to_child, child_to_parent, parent_pid)
                                     : run_parent(parent_to_child, child_to_parent, child_pid);
    mq_close(parent_to_child);
    mq_close(child_to_parent);
    return exit_code;
}
