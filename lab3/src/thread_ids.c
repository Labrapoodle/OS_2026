#include "thread_ids.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Тело потока: сохраняет и печатает свой id.
 * @param arg Указатель на thread_slot_t этого потока.
 * @return NULL.
 */
static void *print_id_worker(void *arg)
{
    thread_slot_t *slot = arg;
    slot->thread_id = (unsigned long)pthread_self();
    printf("thread %d: id=%lu\n", slot->index, slot->thread_id);
    return NULL;
}

int run_id_threads(thread_slot_t *slots, int count)
{
    if (slots == NULL || count <= 0) {
        return -1;
    }
    pthread_t *threads = malloc(sizeof(*threads) * (size_t)count);
    if (threads == NULL) {
        return -1;
    }
    int created = 0;
    for (; created < count; created++) {
        slots[created].index = created;
        if (pthread_create(&threads[created], NULL, print_id_worker, &slots[created]) != 0) {
            break;
        }
    }
    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }
    free(threads);
    return created == count ? 0 : -1;
}
