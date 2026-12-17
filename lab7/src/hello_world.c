/**
 * @file hello_world.c
 * @brief Простейший модуль ядра Linux, выводящий приветствие в журнал ядра.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Simple Hello World kernel module");

/**
 * @brief Точка входа при загрузке модуля в ядро.
 * @return 0 при успешной загрузке модуля.
 */
static int __init hello_world_init(void)
{
    pr_info("hello_world: Hello world!\n");
    return 0;
}

/**
 * @brief Точка выхода при выгрузке модуля из ядра.
 * @return Ничего не возвращает.
 */
static void __exit hello_world_exit(void)
{
    pr_info("hello_world: Goodbye world!\n");
}

module_init(hello_world_init);
module_exit(hello_world_exit);
