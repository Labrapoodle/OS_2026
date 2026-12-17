#include "process_utils.h"

#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

void print_process_ids(const char *process_name)
{
    printf("%s: pid=%d ppid=%d\n", process_name, (int)getpid(), (int)getppid());
    fflush(stdout);
}

pid_t spawn_child(child_task_fn task, const void *arg)
{
    if (task == NULL) {
        return -1;
    }
    /* Сбрасываем буферы, чтобы потомок не продублировал вывод родителя. */
    fflush(NULL);
    pid_t child_pid = fork();
    if (child_pid == 0) {
        int exit_code = task(arg);
        fflush(NULL);
        _exit(exit_code);
    }
    return child_pid;
}

int wait_for_child(pid_t child_pid)
{
    if (child_pid <= 0) {
        return -1;
    }
    int status = 0;
    if (waitpid(child_pid, &status, 0) < 0) {
        return -1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return SIGNAL_EXIT_CODE_BASE + WTERMSIG(status);
    }
    return -1;
}

int wait_for_children(const pid_t *child_pids, size_t child_count)
{
    int result = 0;
    for (size_t i = 0; i < child_count; i++) {
        if (wait_for_child(child_pids[i]) != 0) {
            result = 1;
        }
    }
    return result;
}
