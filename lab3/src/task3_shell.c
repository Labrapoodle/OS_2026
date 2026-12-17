#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"

#define MAX_LINE_LENGTH 1024
#define MAX_ARGS 64
#define EXIT_COMMAND "exit"

/**
 * @brief Задание 3: простой интерпретатор команд (выход по команде exit).
 * @return EXIT_SUCCESS.
 */
int main(void)
{
    char line[MAX_LINE_LENGTH];
    char *args[MAX_ARGS];

    for (;;) {
        printf("myshell> ");
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }
        size_t arg_count = split_command_line(line, args, MAX_ARGS);
        if (arg_count == 0) {
            continue;
        }
        if (strcmp(args[0], EXIT_COMMAND) == 0) {
            break;
        }
        run_command(args);
    }
    return EXIT_SUCCESS;
}
