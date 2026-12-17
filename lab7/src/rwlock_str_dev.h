/**
 * @file rwlock_str_dev.h
 * @brief Общие константы и логика буфера строки для символьного устройства.
 */

#ifndef RWLOCK_STR_DEV_H
#define RWLOCK_STR_DEV_H

#ifdef __KERNEL__
#include <linux/string.h>
#include <linux/types.h>
#else
#include <stddef.h>
#include <string.h>
#endif

/** Максимальная длина хранимой строки (без учёта завершающего нуля). */
#define STR_DEV_MAX_LEN 255U

/** Размер внутреннего буфера строки в байтах (с учётом '\0'). */
#define STR_DEV_BUF_SIZE (STR_DEV_MAX_LEN + 1U)

/** Имя символьного устройства в /dev и /proc/devices. */
#define STR_DEV_NAME "rwlock_str_dev"

/**
 * @brief Формирует строку фиксированного размера во внутреннем буфере.
 * @param dst Буфер назначения размером не менее STR_DEV_BUF_SIZE байт.
 * @param src Входные данные.
 * @param src_len Число байт во входных данных.
 * @return Длина сохранённой строки в байтах (без '\0') или 0 при некорректном dst.
 */
static inline size_t str_dev_format_buffer(char *dst, const char *src, size_t src_len)
{
    size_t copy_len;

    if (!dst) {
        return 0U;
    }

    if (!src || src_len == 0U) {
        dst[0] = '\0';
        return 0U;
    }

    copy_len = src_len;
    if (copy_len > STR_DEV_MAX_LEN) {
        copy_len = STR_DEV_MAX_LEN;
    }
    for (size_t i = 0U; i < copy_len; ++i) {
        dst[i] = src[i];
    }
    dst[copy_len] = '\0';

    return copy_len;
}

#endif /* RWLOCK_STR_DEV_H */
