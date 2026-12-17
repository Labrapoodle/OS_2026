#ifndef CHAT_QUEUE_H
#define CHAT_QUEUE_H

#include <mqueue.h>

/** Максимальная длина текста сообщения вместе с завершающим нулём. */
#define CHAT_MAX_TEXT_LENGTH 256

/** Максимальное число сообщений, ожидающих в одной очереди. */
#define CHAT_QUEUE_CAPACITY 10

/** Вид сообщения, передаваемого по очереди. */
typedef enum {
    /** Обычное текстовое сообщение. */
    CHAT_MESSAGE_TEXT = 0,
    /** Сигнал о том, что собеседник покидает чат. */
    CHAT_MESSAGE_QUIT = 1,
} chat_message_kind_t;

/** Сообщение чата фиксированного размера (так его принимает mq_receive). */
typedef struct {
    /** Вид сообщения. */
    chat_message_kind_t kind;
    /** Текст в кодировке UTF-8, заканчивается нулём. */
    char text[CHAT_MAX_TEXT_LENGTH];
} chat_message_t;

/** Результат операций отправки и приёма. */
typedef enum {
    /** Операция выполнена. */
    CHAT_QUEUE_OK = 0,
    /** За отведённое время сообщение не пришло. */
    CHAT_QUEUE_TIMEOUT = 1,
    /** Системная ошибка или неверные аргументы. */
    CHAT_QUEUE_ERROR = -1,
} chat_queue_status_t;

/**
 * @brief Заполняет сообщение видом и текстом.
 * @param message Заполняемое сообщение (не NULL).
 * @param kind    Вид сообщения.
 * @param text    Текст, заканчивающийся нулём (не NULL), длина меньше CHAT_MAX_TEXT_LENGTH.
 * @return 0 при успехе, -1 если аргумент NULL или текст слишком длинный.
 */
int chat_message_init(chat_message_t *message, chat_message_kind_t kind, const char *text);

/**
 * @brief Создаёт безымянную очередь сообщений для чтения и записи.
 *
 * Очередь создаётся под временным именем, которое сразу удаляется из системы.
 * Очередь живёт, пока открыт хотя бы один дескриптор, а дескрипторы наследуются
 * дочерним процессом при fork(), поэтому после аварийного завершения процессов
 * в системе ничего не остаётся.
 *
 * @param name Временное имя вида "/имя" (одна косая черта в начале), уникальное в системе.
 * @return Дескриптор очереди или (mqd_t)-1 при ошибке (errno выставлен mq_open/mq_unlink),
 *         например, если имя некорректно или очередь с таким именем уже есть.
 */
mqd_t chat_queue_create(const char *name);

/**
 * @brief Отправляет сообщение в очередь; блокируется, если очередь заполнена.
 * @param queue   Дескриптор очереди.
 * @param message Отправляемое сообщение (не NULL).
 * @return CHAT_QUEUE_OK при успехе, CHAT_QUEUE_ERROR при ошибке.
 */
chat_queue_status_t chat_queue_send(mqd_t queue, const chat_message_t *message);

/**
 * @brief Принимает сообщение из очереди, ожидая не дольше заданного времени.
 * @param queue      Дескриптор очереди.
 * @param message    Куда записать принятое сообщение (не NULL).
 * @param timeout_ms Максимальное ожидание в миллисекундах (>= 0, 0 - не ждать).
 * @return CHAT_QUEUE_OK при успехе, CHAT_QUEUE_TIMEOUT если время вышло
 *         (или ожидание прервано сигналом), CHAT_QUEUE_ERROR при ошибке.
 */
chat_queue_status_t chat_queue_receive(mqd_t queue, chat_message_t *message, int timeout_ms);

#endif /* CHAT_QUEUE_H */
