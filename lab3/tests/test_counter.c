#include <stdlib.h>

#include "counter.h"
#include "test_support.h"

#define TEST_THREADS 4
#define TEST_ITERATIONS 100000L

/** @brief Проверяет, что с каждой блокировкой итог точный. @return 0 при успехе. */
static int test_locked_modes_give_exact_result(void)
{
    const sync_mode_t modes[] = {SYNC_MUTEX, SYNC_SPINLOCK, SYNC_RWLOCK};
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        CHECK(run_counter_threads(modes[i], TEST_THREADS, TEST_ITERATIONS) ==
              TEST_THREADS * TEST_ITERATIONS);
    }
    return 0;
}

/** @brief Без синхронизации итог не может превышать ожидаемый. @return 0 при успехе. */
static int test_unsynchronized_result_is_bounded(void)
{
    long result = run_counter_threads(SYNC_NONE, TEST_THREADS, TEST_ITERATIONS);
    CHECK(result > 0);
    CHECK(result <= TEST_THREADS * TEST_ITERATIONS);
    return 0;
}

/** @brief Проверяет граничные случаи и ошибки аргументов. @return 0 при успехе. */
static int test_edge_cases(void)
{
    CHECK(run_counter_threads(SYNC_MUTEX, TEST_THREADS, 0) == 0);
    CHECK(run_counter_threads(SYNC_MUTEX, 1, TEST_ITERATIONS) == TEST_ITERATIONS);
    CHECK(run_counter_threads(SYNC_MUTEX, 0, TEST_ITERATIONS) == -1);
    CHECK(run_counter_threads(SYNC_MUTEX, TEST_THREADS, -1) == -1);
    return 0;
}

/** @brief Запускает все тесты модуля. @return 0, если все прошли. */
int main(void)
{
    int failures = 0;
    failures += test_locked_modes_give_exact_result();
    failures += test_unsynchronized_result_is_bounded();
    failures += test_edge_cases();
    if (failures == 0) {
        printf("OK\n");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
