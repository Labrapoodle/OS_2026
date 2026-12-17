#include <stdlib.h>

#include "thread_ids.h"

#define THREAD_COUNT 5

/**
 * @brief Задание 4: 5 потоков, каждый выводит свой id.
 * @return EXIT_SUCCESS или EXIT_FAILURE при ошибке создания потоков.
 */
int main(void)
{
    thread_slot_t slots[THREAD_COUNT];
    return run_id_threads(slots, THREAD_COUNT) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
