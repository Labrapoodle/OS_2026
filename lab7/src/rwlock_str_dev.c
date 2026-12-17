/**
 * @file rwlock_str_dev.c
 * @brief Модуль ядра с символьным устройством для хранения строки под rwlock.
 */

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/rwlock.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#include "rwlock_str_dev.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Character device storing a fixed-size string protected by rwlock");

static dev_t dev_number;
static struct cdev str_cdev;
static struct class *str_class;

static DEFINE_RWLOCK(str_lock);
static char stored_str[STR_DEV_BUF_SIZE] = "initial";
static size_t stored_len = 7U;

/**
 * @brief Формирует строку фиксированного размера во внутреннем буфере.
 * @param dst Буфер назначения размером не менее STR_DEV_BUF_SIZE байт.
 * @param src Входные данные.
 * @param src_len Число байт во входных данных.
 * @return Длина сохранённой строки в байтах (без '\0').
 * @note При src_len > STR_DEV_MAX_LEN лишние байты отбрасываются.
 */
size_t str_dev_format_buffer(char *dst, const char *src, size_t src_len)
{
    size_t copy_len;

    if (!dst) {
        return 0U;
    }

    if (!src || src_len == 0U) {
        dst[0] = '\0';
        return 0U;
    }

    copy_len = (src_len > STR_DEV_MAX_LEN) ? STR_DEV_MAX_LEN : src_len;
    memcpy(dst, src, copy_len);
    dst[copy_len] = '\0';

    return copy_len;
}

/**
 * @brief Обработчик открытия символьного устройства.
 * @param inode Указатель на inode устройства.
 * @param file Указатель на структуру открытого файла.
 * @return 0 при успешном открытии.
 */
static int str_dev_open(struct inode *inode, struct file *file)
{
    (void)inode;
    (void)file;
    return 0;
}

/**
 * @brief Обработчик закрытия символьного устройства.
 * @param inode Указатель на inode устройства.
 * @param file Указатель на структуру открытого файла.
 * @return 0 при успешном закрытии.
 */
static int str_dev_release(struct inode *inode, struct file *file)
{
    (void)inode;
    (void)file;
    return 0;
}

/**
 * @brief Читает текущую сохранённую строку из устройства в буфер пользователя.
 * @param file Указатель на открытый файл.
 * @param user_buf Буфер в пользовательском пространстве.
 * @param count Максимальное число байт для чтения.
 * @param offset Текущее смещение чтения в файле.
 * @return Число прочитанных байт, 0 при достижении конца строки или отрицательный код ошибки.
 * @return -EFAULT при ошибке копирования в пользовательское пространство.
 */
static ssize_t str_dev_read(struct file *file, char __user *user_buf, size_t count, loff_t *offset)
{
    char local_copy[STR_DEV_BUF_SIZE];
    size_t local_len;
    size_t available;
    size_t to_copy;

    (void)file;

    if (!offset || *offset < 0) {
        return -EINVAL;
    }

    read_lock(&str_lock);
    local_len = stored_len;
    memcpy(local_copy, stored_str, local_len + 1U);
    read_unlock(&str_lock);

    if ((size_t)*offset >= local_len) {
        return 0;
    }

    available = local_len - (size_t)*offset;
    to_copy = (count < available) ? count : available;

    if (copy_to_user(user_buf, local_copy + (size_t)*offset, to_copy) != 0) {
        return -EFAULT;
    }

    *offset += (loff_t)to_copy;
    return (ssize_t)to_copy;
}

/**
 * @brief Заменяет сохранённую строку новыми данными из пользовательского пространства.
 * @param file Указатель на открытый файл.
 * @param user_buf Буфер с новыми данными в пользовательском пространстве.
 * @param count Число байт для записи.
 * @param offset Смещение записи (не используется, перезапись всегда с начала).
 * @return Число принятых байт или отрицательный код ошибки.
 * @return -EFAULT при ошибке копирования из пользовательского пространства.
 */
static ssize_t str_dev_write(struct file *file, const char __user *user_buf, size_t count, loff_t *offset)
{
    char incoming[STR_DEV_BUF_SIZE];
    size_t copy_len;
    size_t new_len;

    (void)file;
    (void)offset;

    if (count > 0U && !user_buf) {
        return -EFAULT;
    }

    copy_len = (count > STR_DEV_MAX_LEN) ? STR_DEV_MAX_LEN : count;
    if (copy_len > 0U && copy_from_user(incoming, user_buf, copy_len) != 0) {
        return -EFAULT;
    }

    write_lock(&str_lock);
    new_len = str_dev_format_buffer(stored_str, incoming, copy_len);
    stored_len = new_len;
    write_unlock(&str_lock);

    return (ssize_t)count;
}

static const struct file_operations str_dev_fops = {
    .owner = THIS_MODULE,
    .open = str_dev_open,
    .release = str_dev_release,
    .read = str_dev_read,
    .write = str_dev_write,
};

/**
 * @brief Регистрирует символьное устройство и класс в /dev.
 * @return 0 при успехе или отрицательный код ошибки ядра.
 */
static int __init str_dev_init(void)
{
    int err;
    struct device *dev_ret;

    err = alloc_chrdev_region(&dev_number, 0, 1, STR_DEV_NAME);
    if (err < 0) {
        pr_err("%s: alloc_chrdev_region failed: %d\n", STR_DEV_NAME, err);
        return err;
    }

    cdev_init(&str_cdev, &str_dev_fops);
    str_cdev.owner = THIS_MODULE;

    err = cdev_add(&str_cdev, dev_number, 1);
    if (err < 0) {
        pr_err("%s: cdev_add failed: %d\n", STR_DEV_NAME, err);
        unregister_chrdev_region(dev_number, 1);
        return err;
    }

    str_class = class_create(STR_DEV_NAME);
    if (IS_ERR(str_class)) {
        err = (int)PTR_ERR(str_class);
        pr_err("%s: class_create failed: %d\n", STR_DEV_NAME, err);
        cdev_del(&str_cdev);
        unregister_chrdev_region(dev_number, 1);
        return err;
    }

    dev_ret = device_create(str_class, NULL, dev_number, NULL, STR_DEV_NAME);
    if (IS_ERR(dev_ret)) {
        err = (int)PTR_ERR(dev_ret);
        pr_err("%s: device_create failed: %d\n", STR_DEV_NAME, err);
        class_destroy(str_class);
        cdev_del(&str_cdev);
        unregister_chrdev_region(dev_number, 1);
        return err;
    }

    pr_info("%s: registered (major=%d, minor=%d)\n",
            STR_DEV_NAME, MAJOR(dev_number), MINOR(dev_number));
    return 0;
}

/**
 * @brief Удаляет устройство, класс и освобождает номера символьного устройства.
 * @return Ничего не возвращает.
 */
static void __exit str_dev_exit(void)
{
    device_destroy(str_class, dev_number);
    class_destroy(str_class);
    cdev_del(&str_cdev);
    unregister_chrdev_region(dev_number, 1);
    pr_info("%s: unregistered\n", STR_DEV_NAME);
}

module_init(str_dev_init);
module_exit(str_dev_exit);