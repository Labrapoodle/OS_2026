#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "chat_pipe.h"
#include "chat_session.h"

/**
 * @brief Закрывает неиспользуемые концы каналов и ведёт диалог потомка.
 * @param pipes Каналы, созданные родителем до fork.
 * @return EXIT_SUCCESS или EXIT_FAILURE.
 */
static int run_child(const ChatPipes *pipes)
{
    close(pipes->parent_to_child[1]);
    close(pipes->child_to_parent[0]);

    ChatSession session = {STDIN_FILENO, pipes->parent_to_child[0], pipes->child_to_parent[1], stdout, "child",
                           "parent"};
    int result = chat_session_run(&session, false);

    close(pipes->parent_to_child[0]);
    close(pipes->child_to_parent[1]);
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * @brief Закрывает неиспользуемые концы, ведёт диалог родителя и ждёт потомка.
 * @param pipes Каналы, созданные до fork.
 * @param child Идентификатор процесса-потомка.
 * @return EXIT_SUCCESS или EXIT_FAILURE.
 */
static int run_parent(const ChatPipes *pipes, pid_t child)
{
    close(pipes->parent_to_child[0]);
    close(pipes->child_to_parent[1]);

    ChatSession session = {STDIN_FILENO, pipes->child_to_parent[0], pipes->parent_to_child[1], stdout, "parent",
                           "child"};
    int result = chat_session_run(&session, true);

    close(pipes->child_to_parent[0]);
    close(pipes->parent_to_child[1]);

    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        perror("waitpid");
        return EXIT_FAILURE;
    }
    return (result == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * @brief Создаёт каналы, порождает потомка и запускает чат.
 * @return EXIT_SUCCESS при штатном завершении, иначе EXIT_FAILURE.
 */
int main(void)
{
    signal(SIGPIPE, SIG_IGN);

    ChatPipes pipes;
    if (chat_pipes_create(&pipes) != 0) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (child == 0) {
        return run_child(&pipes);
    }
    return run_parent(&pipes, child);
}
