#include "shell.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "process_utils.h"

#define WHITESPACE_DELIMITERS " \t\r\n"
#define EXEC_FAILED_EXIT_CODE 127

size_t split_command_line(char *line, char **argv, size_t max_args)
{
    if (line == NULL || argv == NULL || max_args == 0) {
        return 0;
    }
    size_t word_count = 0;
    char *save_ptr = NULL;
    char *word = strtok_r(line, WHITESPACE_DELIMITERS, &save_ptr);
    while (word != NULL && word_count < max_args - 1) {
        argv[word_count++] = word;
        word = strtok_r(NULL, WHITESPACE_DELIMITERS, &save_ptr);
    }
    argv[word_count] = NULL;
    return word_count;
}

/**
 * @brief Задача потомка: заменяет процесс запрашиваемой программой.
 * @param arg NULL-терминированный массив argv (char **).
 * @return EXEC_FAILED_EXIT_CODE, если execvp не удался.
 */
static int exec_task(const void *arg)
{
    char *const *argv = (char *const *)arg;
    execvp(argv[0], argv);
    perror(argv[0]);
    return EXEC_FAILED_EXIT_CODE;
}

int run_command(char **argv)
{
    if (argv == NULL || argv[0] == NULL) {
        return -1;
    }
    pid_t child_pid = spawn_child(exec_task, (const void *)argv);
    return wait_for_child(child_pid);
}
