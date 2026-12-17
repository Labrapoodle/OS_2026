#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include <stdio.h>
#include <stdlib.h>

/* Завершает тест с ненулевым кодом, если условие ложно. */
#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: проверка не прошла: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    } while (0)

/* Запускает тестовую функцию и печатает её имя при успехе. */
#define RUN_TEST(test_function)                                                                                        \
    do {                                                                                                               \
        test_function();                                                                                               \
        printf("ok: %s\n", #test_function);                                                                            \
    } while (0)

#endif
