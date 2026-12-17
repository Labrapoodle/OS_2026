/**
 * @file test_rwlock_str_dev.c
 * @brief Модульные тесты для логики форматирования буфера символьного устройства.
 */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "rwlock_str_dev.h"

/**
 * @brief Проверяет штатную запись и замену старой строки новой.
 * @return Ничего не возвращает.
 */
static void test_normal_and_replace(void)
{
    char buf[STR_DEV_BUF_SIZE];
    size_t len;

    len = str_dev_format_buffer(buf, "first", 5U);
    assert(len == 5U);
    assert(strcmp(buf, "first") == 0);

    len = str_dev_format_buffer(buf, "second", 6U);
    assert(len == 6U);
    assert(strcmp(buf, "second") == 0);
}

/**
 * @brief Проверяет граничные случаи: пустую строку и усечение длинной строки.
 * @return Ничего не возвращает.
 */
static void test_edge_cases(void)
{
    char buf[STR_DEV_BUF_SIZE];
    char long_input[STR_DEV_BUF_SIZE + 50U];
    size_t len;

    for (size_t i = 0U; i < sizeof(long_input); ++i) {
        long_input[i] = 'a';
    }
    len = str_dev_format_buffer(buf, long_input, sizeof(long_input));
    assert(len == STR_DEV_MAX_LEN);
    assert(buf[STR_DEV_MAX_LEN] == '\0');
    assert(strlen(buf) == STR_DEV_MAX_LEN);

    len = str_dev_format_buffer(buf, "", 0U);
    assert(len == 0U);
    assert(buf[0] == '\0');
}

/**
 * @brief Проверяет обработку некорректных/нулевых указателей.
 * @return Ничего не возвращает.
 */
static void test_null_pointers(void)
{
    char buf[STR_DEV_BUF_SIZE] = "keep";
    size_t len;

    len = str_dev_format_buffer(NULL, "abc", 3U);
    assert(len == 0U);

    len = str_dev_format_buffer(buf, NULL, 3U);
    assert(len == 0U);
    assert(buf[0] == '\0');
}

/**
 * @brief Запускает все тесты модуля.
 * @return 0 при успешном прохождении всех проверок.
 */
int main(void)
{
    test_normal_and_replace();
    test_edge_cases();
    test_null_pointers();
    printf("test_rwlock_str_dev: OK\n");
    return 0;
}
