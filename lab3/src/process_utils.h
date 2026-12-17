#ifndef PROCESS_UTILS_H
#define PROCESS_UTILS_H

#include <stddef.h>
#include <sys/types.h>

/** Код завершения = эта база + номер сигнала, если процесс убит сигналом. */
#define SIGNAL_EXIT_CODE_BASE 128

/** Тип функции, которую выполняет дочерний процесс. Возвращает код завершения. */
typedef int (*child_task_fn)(const void *arg);

/**
 * @brief Печатает имя процесса, его pid и ppid.
 * @param process_name Имя для вывода (не NULL).
 */
void print_process_ids(const char *process_name);

/**
 * @brief Порождает дочерний процесс, который выполняет задачу и завершается.
 * @param task Функция дочернего процесса (не NULL).
 * @param arg  Аргумент, передаваемый в task.
 * @return pid потомка в родителе или -1 при ошибке fork или если task == NULL.
 */
pid_t spawn_child(child_task_fn task, const void *arg);

/**
 * @brief Ждёт завершения дочернего процесса и возвращает его статус.
 * @param child_pid pid потомка (> 0).
 * @return Код завершения, 128 + номер сигнала при гибели от сигнала,
 *         или -1 при ошибке (в том числе при некорректном pid).
 */
int wait_for_child(pid_t child_pid);

/**
 * @brief Ждёт завершения всех перечисленных потомков.
 * @param child_pids  Массив pid потомков.
 * @param child_count Количество элементов в массиве.
 * @return 0, если все потомки завершились с кодом 0, иначе 1.
 */
int wait_for_children(const pid_t *child_pids, size_t child_count);

#endif
