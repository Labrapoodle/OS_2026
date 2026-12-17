#include <stdio.h>
#include <stdlib.h>

#include "counter.h"

#define THREAD_COUNT 4
#define ITERATIONS_PER_THREAD 1000000L

/**
 * @brief Задание 5: демонстрация гонки данных на общем счётчике.
 * @return EXIT_SUCCESS или EXIT_FAILURE при ошибке.
 */
int main(void)
{
    long actual = run_counter_threads(SYNC_NONE, THREAD_COUNT, ITERATIONS_PER_THREAD);
    if (actual < 0) {
        fprintf(stderr, "failed to run threads\n");
        return EXIT_FAILURE;
    }
    printf("expected: %ld\nactual:   %ld\n", THREAD_COUNT * ITERATIONS_PER_THREAD, actual);
    return EXIT_SUCCESS;
}
