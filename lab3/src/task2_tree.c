#include <stdlib.h>

#include "process_utils.h"

#define PROCESS1_CHILDREN 2

/**
 * @brief Листовой процесс: печатает свои pid/ppid.
 * @param arg Имя процесса (const char *).
 * @return EXIT_SUCCESS.
 */
static int leaf_task(const void *arg)
{
    print_process_ids(arg);
    return EXIT_SUCCESS;
}

/**
 * @brief Процесс1: порождает процесс3 и процесс4 и ждёт их.
 * @param arg Имя процесса (const char *).
 * @return 0, если оба потомка завершились успешно, иначе 1.
 */
static int process1_task(const void *arg)
{
    print_process_ids(arg);
    pid_t children[PROCESS1_CHILDREN];
    children[0] = spawn_child(leaf_task, "process3");
    children[1] = spawn_child(leaf_task, "process4");
    return wait_for_children(children, PROCESS1_CHILDREN);
}

/**
 * @brief Процесс2: порождает процесс5 и ждёт его.
 * @param arg Имя процесса (const char *).
 * @return 0, если потомок завершился успешно, иначе 1.
 */
static int process2_task(const void *arg)
{
    print_process_ids(arg);
    pid_t child = spawn_child(leaf_task, "process5");
    return wait_for_children(&child, 1);
}

/**
 * @brief Задание 2: дерево процессов main -> (1 -> (3, 4)), (2 -> 5).
 * @return EXIT_SUCCESS, если все процессы завершились успешно.
 */
int main(void)
{
    print_process_ids("main");
    pid_t children[2];
    children[0] = spawn_child(process1_task, "process1");
    children[1] = spawn_child(process2_task, "process2");
    return wait_for_children(children, 2) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
