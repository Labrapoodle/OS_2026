#ifndef THREAD_IDS_H
#define THREAD_IDS_H

/** Данные одного потока: порядковый номер и его идентификатор. */
typedef struct {
    int index;
    unsigned long thread_id;
} thread_slot_t;

/**
 * @brief Запускает count потоков, каждый печатает свой id, и ждёт их.
 * @param slots Массив из count элементов; сюда записываются номера и id потоков.
 * @param count Количество потоков (> 0).
 * @return 0 при успехе, -1 при некорректных аргументах или ошибке pthread.
 */
int run_id_threads(thread_slot_t *slots, int count);

#endif
