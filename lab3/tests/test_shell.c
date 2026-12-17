#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "test_support.h"

#define TEST_MAX_ARGS 8

/** @brief Проверяет разбор строки с лишними пробелами и табами. @return 0 при успехе. */
static int test_split_handles_extra_whitespace(void)
{
    char line[] = "  ls \t -l   /tmp\n";
    char *args[TEST_MAX_ARGS];
    CHECK(split_command_line(line, args, TEST_MAX_ARGS) == 3);
    CHECK(strcmp(args[0], "ls") == 0);
    CHECK(strcmp(args[1], "-l") == 0);
    CHECK(strcmp(args[2], "/tmp") == 0);
    CHECK(args[3] == NULL);
    return 0;
}

/** @brief Проверяет, что пустая строка даёт ноль слов. @return 0 при успехе. */
static int test_split_empty_line(void)
{
    char line[] = " \n";
    char *args[TEST_MAX_ARGS];
    CHECK(split_command_line(line, args, TEST_MAX_ARGS) == 0);
    CHECK(args[0] == NULL);
    return 0;
}

/** @brief Проверяет ограничение числа слов размером массива. @return 0 при успехе. */
static int test_split_respects_max_args(void)
{
    char line[] = "a b c d";
    char *args[3];
    CHECK(split_command_line(line, args, 3) == 2);
    CHECK(args[2] == NULL);
    return 0;
}

/** @brief Проверяет коды завершения запущенных команд. @return 0 при успехе. */
static int test_run_command_exit_codes(void)
{
    char *success_command[] = {"true", NULL};
    char *failure_command[] = {"false", NULL};
    char *custom_code_command[] = {"sh", "-c", "exit 5", NULL};
    CHECK(run_command(success_command) == 0);
    CHECK(run_command(failure_command) == 1);
    CHECK(run_command(custom_code_command) == 5);
    return 0;
}

/** @brief Проверяет обработку несуществующей программы и пустой команды. @return 0 при успехе. */
static int test_run_command_errors(void)
{
    char *missing_command[] = {"no_such_program_xyz", NULL};
    char *empty_command[] = {NULL};
    CHECK(run_command(missing_command) == 127);
    CHECK(run_command(empty_command) == -1);
    CHECK(run_command(NULL) == -1);
    return 0;
}

/** @brief Запускает все тесты модуля. @return 0, если все прошли. */
int main(void)
{
    int failures = 0;
    failures += test_split_handles_extra_whitespace();
    failures += test_split_empty_line();
    failures += test_split_respects_max_args();
    failures += test_run_command_exit_codes();
    failures += test_run_command_errors();
    if (failures == 0) {
        printf("OK\n");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
