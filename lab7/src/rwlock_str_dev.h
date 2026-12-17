/**
 * @file rwlock_str_dev.h
 * @brief Общие константы и интерфейс буфера строки для символьного устройства.
 */

#ifndef RWLOCK_STR_DEV_H
#define RWLOCK_STR_DEV_H

#include <linux/types.h>

/** Максимальная длина хранимой строки (без учёта завершающего нуля). */
#define STR_DEV_MAX_LEN 255U

/** Размер внутреннего буфера строки в байтах (с учётом '\0'). */
#define STR_DEV_BUF_SIZE (STR_DEV_MAX_LEN + 1U)

/** Имя символьного устройства в /dev и /proc/devices. */
#define STR_DEV_NAME "rwlock_str_dev"

/**
 * @brief Копирует строку во внутренний буфер с безопасным усечением по размеру.
 * @param dst Буфер назначения фиксированного размера STR_DEV_BUF_SIZE.
 * @param src Исходная строка (не обязательно null-terminated, если задан src_len).
 * @param src_len Количество байт для копирования из src.
 * @return Количество полезных байт (без '\0'), записанных в dst.
 */
size_t str_dev_format_buffer(char *dst, const char *src, size_t src_len);

#endif /* RWLOCK_STR_DEV_H */