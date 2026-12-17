#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include <stdio.h>
#include <stdlib.h>

/** Проверяет условие; при нарушении печатает место и завершает тест с ошибкой. */
#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: не выполнено условие: %s\n", __FILE__, __LINE__, #condition);                      \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

/** Запускает тестовую функцию и печатает её имя. */
#define RUN_TEST(test_function) run_test(#test_function, (test_function))

/**
 * @brief Выполняет один тест и сообщает об успехе (при провале CHECK завершает процесс).
 * @param name          Имя теста для вывода.
 * @param test_function Тестовая функция без аргументов.
 */
static inline void run_test(const char *name, void (*test_function)(void))
{
    test_function();
    printf("[ OK ] %s\n", name);
}

#endif /* TEST_SUPPORT_H */
