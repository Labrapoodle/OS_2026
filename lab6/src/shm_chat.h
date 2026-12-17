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
    CHAT_ROLE_PARENT = 0, /**< Родительский процесс. */
    CHAT_ROLE_CHILD = 1   /**< Дочерний процесс. */
} chat_role_t;

/** @brief Одно сообщение в разделяемой памяти. */
typedef struct {
    chat_role_t sender;                   /**< Отправитель сообщения. */
    char text[SHM_CHAT_MSG_MAX + 1U];     /**< Текст сообщения с нуль-терминатором. */
} chat_message_t;

/** @brief Однонаправленный кольцевой буфер сообщений в разделяемой памяти. */
typedef struct {
    size_t head;                                   /**< Индекс следующего чтения. */
    size_t tail;                                   /**< Индекс следующей записи. */
    size_t count;                                  /**< Текущее число сообщений в очереди. */
    chat_message_t messages[SHM_CHAT_QUEUE_CAP];   /**< Хранилище сообщений. */
} chat_ring_t;

/** @brief Управляющая структура сегмента разделяемой памяти чата. */
typedef struct {
    sem_t mutex;                 /**< Семафор-мьютекс для атомарного доступа к очередям. */
    sem_t parent_to_child_sem;   /**< Сигнал дочернему процессу о новом сообщении. */
    sem_t child_to_parent_sem;   /**< Сигнал родительскому процессу о новом сообщении. */
    bool stop_requested;         /**< Флаг штатного завершения сеанса чата. */
    chat_ring_t to_child;        /**< Очередь сообщений от родителя к потомку. */
    chat_ring_t to_parent;       /**< Очередь сообщений от потомка к родителю. */
} shm_chat_state_t;

/** @brief Дескриптор подключённого сегмента разделяемой памяти на стороне процесса. */
typedef struct {
    char name[SHM_CHAT_NAME_MAX]; /**< Имя POSIX shared memory объекта. */
    int fd;                       /**< Файловый дескриптор разделяемой памяти (-1 если закрыт). */
    shm_chat_state_t *state;      /**< Указатель на отображённую структуру состояния. */
    bool is_owner;                /**< Признак процесса-владельца, создавшего сегмент. */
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
int shm_chat_recv(shm_chat_handle_t *handle, chat_role_t receiver, chat_message_t *out_msg,
                  int timeout_ms);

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