#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include <stdio.h>

/** Проверяет условие; при ошибке печатает место и возвращает 1 из теста. */
#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);                              \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

#endif
