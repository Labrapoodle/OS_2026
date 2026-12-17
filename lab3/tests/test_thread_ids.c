#include <stdlib.h>

#include "test_support.h"
#include "thread_ids.h"

#define TEST_THREAD_COUNT 5

/** @brief Проверяет, что запущено нужное число потоков с разными id. @return 0 при успехе. */
static int test_threads_have_distinct_ids(void)
{
    thread_slot_t slots[TEST_THREAD_COUNT];
    CHECK(run_id_threads(slots, TEST_THREAD_COUNT) == 0);
    for (int i = 0; i < TEST_THREAD_COUNT; i++) {
        CHECK(slots[i].index == i);
        for (int j = i + 1; j < TEST_THREAD_COUNT; j++) {
            CHECK(slots[i].thread_id != slots[j].thread_id);
        }
    }
    return 0;
}

/** @brief Проверяет обработку некорректных аргументов. @return 0 при успехе. */
static int test_invalid_arguments_are_rejected(void)
{
    thread_slot_t slot;
    CHECK(run_id_threads(NULL, TEST_THREAD_COUNT) == -1);
    CHECK(run_id_threads(&slot, 0) == -1);
    return 0;
}

/** @brief Запускает все тесты модуля. @return 0, если все прошли. */
int main(void)
{
    int failures = 0;
    failures += test_threads_have_distinct_ids();
    failures += test_invalid_arguments_are_rejected();
    if (failures == 0) {
        printf("OK\n");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
