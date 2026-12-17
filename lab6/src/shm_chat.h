#ifndef SHM_CHAT_H
#define SHM_CHAT_H

#include <semaphore.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

/** @brief Максимальная длина имени объекта разделяемой памяти в байтах. */
#define SHM_CHAT_NAME_MAX 64U

/** @brief Максимальная длина одного текстового сообщения (без учёта нуль-терминатора). */
#define SHM_CHAT_MSG_MAX 256U

/** @brief Ёмкость кольцевого буфера сообщений в каждом направлении. */
#define SHM_CHAT_QUEUE_CAP 16U

/** @brief Идентификатор роли участника чата. */
typedef enum {
    /** Родительский процесс. */
    CHAT_ROLE_PARENT = 0,
    /** Дочерний процесс. */
    CHAT_ROLE_CHILD = 1,
} chat_role_t;

/** @brief Одно сообщение в разделяемой памяти. */
typedef struct {
    /** Отправитель сообщения. */
    chat_role_t sender;
    /** Текст сообщения с нуль-терминатором. */
    char text[SHM_CHAT_MSG_MAX + 1U];
} chat_message_t;

/** @brief Однонаправленный кольцевой буфер сообщений в разделяемой памяти. */
typedef struct {
    /** Индекс следующего чтения. */
    size_t head;
    /** Индекс следующей записи. */
    size_t tail;
    /** Текущее число сообщений в очереди. */
    size_t count;
    /** Хранилище сообщений. */
    chat_message_t messages[SHM_CHAT_QUEUE_CAP];
} chat_ring_t;

/** @brief Управляющая структура сегмента разделяемой памяти чата. */
typedef struct {
    /** Семафор-мьютекс для атомарного доступа к очередям. */
    sem_t mutex;
    /** Сигнал дочернему процессу о новом сообщении. */
    sem_t parent_to_child_sem;
    /** Сигнал родительскому процессу о новом сообщении. */
    sem_t child_to_parent_sem;
    /** Флаг штатного завершения сеанса чата. */
    bool stop_requested;
    /** Очередь сообщений от родителя к потомку. */
    chat_ring_t to_child;
    /** Очередь сообщений от потомка к родителю. */
    chat_ring_t to_parent;
} shm_chat_state_t;

/** @brief Дескриптор подключённого сегмента разделяемой памяти на стороне процесса. */
typedef struct {
    /** Имя POSIX shared memory объекта. */
    char name[SHM_CHAT_NAME_MAX];
    /** Файловый дескриптор разделяемой памяти (-1 если закрыт). */
    int fd;
    /** Указатель на отображённую структуру состояния. */
    shm_chat_state_t *state;
    /** Признак процесса-владельца, создавшего сегмент. */
    bool is_owner;
} shm_chat_handle_t;

/**
 * @brief Создаёт и инициализирует новый сегмент разделяемой памяти и семафоры.
 * @param handle Указатель на заполняемый дескриптор чата.
 * @param name Имя POSIX shared memory (начинается с '/', длина до SHM_CHAT_NAME_MAX - 1).
 * @return 0 при успехе, -1 при ошибке (устанавливает errno).
 */
int shm_chat_create(shm_chat_handle_t *handle, const char *name);

/**
 * @brief Подключается к существующему сегменту разделяемой памяти.
 * @param handle Указатель на заполняемый дескриптор чата.
 * @param name Имя существующего POSIX shared memory объекта.
 * @return 0 при успехе, -1 при ошибке (устанавливает errno).
 */
int shm_chat_open(shm_chat_handle_t *handle, const char *name);

/**
 * @brief Отправляет сообщение от указанной роли в очередь собеседника.
 * @param handle Дескриптор активного сегмента разделяемой памяти.
 * @param sender Роль отправителя (CHAT_ROLE_PARENT или CHAT_ROLE_CHILD).
 * @param text Текст сообщения (не NULL, не пустой, длина <= SHM_CHAT_MSG_MAX).
 * @return 0 при успехе, -1 при ошибке (EINVAL, EMSGSIZE, ENOSPC и др.).
 */
int shm_chat_send(shm_chat_handle_t *handle, chat_role_t sender, const char *text);

/**
 * @brief Ожидает и извлекает следующее сообщение, адресованное получателю `receiver`.
 * @param handle Дескриптор активного сегмента разделяемой памяти.
 * @param receiver Роль получателя (CHAT_ROLE_PARENT или CHAT_ROLE_CHILD).
 * @param out_msg Буфер для извлечённого сообщения.
 * @param timeout_ms Таймаут ожидания в миллисекундах (< 0 — ждать бесконечно).
 * @return 1 при получении сообщения, 0 при таймауте или запросе остановки, -1 при ошибке.
 */
int shm_chat_recv(shm_chat_handle_t *handle, chat_role_t receiver, chat_message_t *out_msg, int timeout_ms);

/**
 * @brief Устанавливает флаг остановки и будит ожидающие процессы через семафоры.
 * @param handle Дескриптор сегмента разделяемой памяти.
 * @return 0 при успехе, -1 при ошибке.
 */
int shm_chat_request_stop(shm_chat_handle_t *handle);

/**
 * @brief Проверяет, запрошена ли остановка чата.
 * @param handle Дескриптор сегмента разделяемой памяти.
 * @param out_stopped Выходной флаг состояния остановки.
 * @return 0 при успехе, -1 при ошибке.
 */
int shm_chat_is_stopped(shm_chat_handle_t *handle, bool *out_stopped);

/**
 * @brief Освобождает ресурсы отображения, семафоры и при необходимости удаляет shm-объект.
 * @param handle Дескриптор сегмента разделяемой памяти.
 * @return 0 при успехе, -1 при ошибке закрытия/очистки.
 */
int shm_chat_close(shm_chat_handle_t *handle);

#endif /* SHM_CHAT_H */
