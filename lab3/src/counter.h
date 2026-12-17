#ifndef COUNTER_H
#define COUNTER_H

/** Способ защиты общего счётчика. */
typedef enum {
    SYNC_NONE,     /**< без защиты (гонка данных) */
    SYNC_MUTEX,    /**< pthread_mutex */
    SYNC_SPINLOCK, /**< pthread_spin_lock */
    SYNC_RWLOCK    /**< pthread_rwlock (блокировка на запись) */
} sync_mode_t;

/**
 * @brief Запускает потоки, каждый из которых инкрементирует один общий счётчик.
 * @param mode                  Способ синхронизации.
 * @param thread_count          Количество потоков (> 0).
 * @param iterations_per_thread Число инкрементов в каждом потоке (>= 0).
 * @return Итоговое значение счётчика или -1 при ошибке. Без синхронизации
 *         значение может быть меньше thread_count * iterations_per_thread.
 */
long run_counter_threads(sync_mode_t mode, int thread_count, long iterations_per_thread);

#endif
