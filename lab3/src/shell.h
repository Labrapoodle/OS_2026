#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>

/**
 * @brief Делит строку на слова по пробельным символам (изменяет строку).
 * @param line     Изменяемая строка команды.
 * @param argv     Массив для указателей на слова; завершается NULL.
 * @param max_args Размер массива argv (включая место под завершающий NULL).
 * @return Количество найденных слов (не больше max_args - 1).
 */
size_t split_command_line(char *line, char **argv, size_t max_args);

/**
 * @brief Запускает программу в дочернем процессе и ждёт её завершения.
 * @param argv NULL-терминированный массив: имя программы и её опции.
 * @return Код завершения программы, 127 если запустить её не удалось,
 *         -1 при ошибке fork/wait или пустом argv.
 */
int run_command(char **argv);

#endif
