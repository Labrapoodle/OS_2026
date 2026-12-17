#include <signal.h>
#include <stdlib.h>

#include "process_utils.h"
#include "test_support.h"

/** @brief Задача потомка: завершается с кодом 7. @return 7. */
static int return_seven_task(const void *arg)
{
    (void)arg;
    return 7;
}

/** @brief Задача потомка: завершается успешно. @return 0. */
static int return_zero_task(const void *arg)
{
    (void)arg;
    return 0;
}

/** @brief Задача потомка: убивает себя сигналом SIGKILL. @return 0 (недостижимо). */
static int kill_self_task(const void *arg)
{
    (void)arg;
    raise(SIGKILL);
    return 0;
}

/** @brief Проверяет, что код завершения потомка доходит до родителя. @return 0 при успехе. */
static int test_exit_code_is_returned(void)
{
    pid_t child_pid = spawn_child(return_seven_task, NULL);
    CHECK(child_pid > 0);
    CHECK(wait_for_child(child_pid) == 7);
    return 0;
}

/** @brief Проверяет статус потомка, убитого сигналом. @return 0 при успехе. */
static int test_signal_termination_is_reported(void)
{
    pid_t child_pid = spawn_child(kill_self_task, NULL);
    CHECK(child_pid > 0);
    CHECK(wait_for_child(child_pid) == SIGNAL_EXIT_CODE_BASE + SIGKILL);
    return 0;
}

/** @brief Проверяет обработку некорректных аргументов. @return 0 при успехе. */
static int test_invalid_arguments_are_rejected(void)
{
    CHECK(spawn_child(NULL, NULL) == -1);
    CHECK(wait_for_child(-1) == -1);
    CHECK(wait_for_child(0) == -1);
    return 0;
}

/** @brief Проверяет агрегирование результатов в wait_for_children. @return 0 при успехе. */
static int test_wait_for_children_aggregates_results(void)
{
    const pid_t all_ok[2] = {spawn_child(return_zero_task, NULL), spawn_child(return_zero_task, NULL)};
    CHECK(wait_for_children(all_ok, 2) == 0);

    const pid_t one_failed[2] = {spawn_child(return_zero_task, NULL), spawn_child(return_seven_task, NULL)};
    CHECK(wait_for_children(one_failed, 2) == 1);
    return 0;
}

/** @brief Запускает все тесты модуля. @return 0, если все прошли. */
int main(void)
{
    int failures = 0;
    failures += test_exit_code_is_returned();
    failures += test_signal_termination_is_reported();
    failures += test_invalid_arguments_are_rejected();
    failures += test_wait_for_children_aggregates_results();
    if (failures == 0) {
        printf("OK\n");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
