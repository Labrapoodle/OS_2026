#include <stdio.h>
#include <stdlib.h>

#include "process_utils.h"

#define CHILD_EXIT_CODE 42

/**
 * @brief Задача дочернего процесса: печатает pid/ppid и завершается с кодом 42.
 * @param arg Не используется.
 * @return CHILD_EXIT_CODE.
 */
static int child_task(const void *arg)
{
    (void)arg;
    print_process_ids("child");
    return CHILD_EXIT_CODE;
}

/**
 * @brief Задание 1: родитель порождает потомка и выводит его статус завершения.
 * @return EXIT_SUCCESS или EXIT_FAILURE, если fork не удался.
 */
int main(void)
{
    print_process_ids("parent");
    pid_t child_pid = spawn_child(child_task, NULL);
    if (child_pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    int exit_status = wait_for_child(child_pid);
    printf("parent: child %d exited with status %d\n", (int)child_pid, exit_status);
    return EXIT_SUCCESS;
}
