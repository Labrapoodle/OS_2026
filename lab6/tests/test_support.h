#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include <stdio.h>
#include <stdlib.h>

#define TEST_ASSERT(cond)                                                                                              \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "ASSERT FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond);                                \
            exit(1);                                                                                                   \
        }                                                                                                              \
    } while (0)

#endif /* TEST_SUPPORT_H */
