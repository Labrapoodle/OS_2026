#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "counter.h"

#define THREAD_COUNT 4
#define ITERATIONS_PER_THREAD 1000000L
#define VARIANT_COUNT 3

/** Вариант синхронизации с названием для вывода. */
typedef struct {
    const char *name;
    sync_mode_t mode;
} sync_variant_t;

/**
 * @brief Считает разницу между двумя моментами времени.
 * @param start Начало.
 * @param end   Конец.
 * @return Прошедшее время в секундах.
 */
static double elapsed_seconds(const struct timespec *start, const struct timespec *end)
{
    return (double)(end->tv_sec - start->tv_sec) + (double)(end->tv_nsec - start->tv_nsec) / 1e9;
}

/**
 * @brief Задание 6: счётчик под mutex, spinlock и rwlock, с замером времени.
 * @return EXIT_SUCCESS или EXIT_FAILURE при ошибке.
 */
int main(void)
{
    const sync_variant_t variants[VARIANT_COUNT] = {
        {"pthread_mutex", SYNC_MUTEX},
        {"pthread_spin_lock", SYNC_SPINLOCK},
        {"pthread_rwlock", SYNC_RWLOCK},
    };

    printf("expected: %ld\n", THREAD_COUNT * ITERATIONS_PER_THREAD);
    for (int i = 0; i < VARIANT_COUNT; i++) {
        struct timespec start;
        struct timespec end;
        clock_gettime(CLOCK_MONOTONIC, &start);
        long actual = run_counter_threads(variants[i].mode, THREAD_COUNT, ITERATIONS_PER_THREAD);
        clock_gettime(CLOCK_MONOTONIC, &end);
        if (actual < 0) {
            fprintf(stderr, "failed to run threads\n");
            return EXIT_FAILURE;
        }
        printf("%-18s actual: %ld, time: %.3f s\n", variants[i].name, actual,
               elapsed_seconds(&start, &end));
    }
    return EXIT_SUCCESS;
}
