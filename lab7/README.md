# Лабораторная работа №7. Модули ядра Linux

**Студент:** Алейников К. А., группа ИВ-422

## Задание
Написать модуль ядра Linux «Hello world!» и модуль ядра, реализующий символьное устройство с операциями чтения и записи, хранящее строку фиксированного размера с перезаписью при записи и защитой доступа через `rwlock`.

## Окружение
- ОС: Linux (ядро 6.x)
- Компилятор: gcc 13
- Инструменты сборки и проверки: make, cppcheck, clang-tidy, clang-format

## Сборка и запуск
    make build
    sudo insmod build/hello_world.ko
    sudo rmmod hello_world
    sudo insmod build/rwlock_str_dev.ko
    echo "hello" | sudo tee /dev/rwlock_str_dev
    cat /dev/rwlock_str_dev
    sudo rmmod rwlock_str_dev

## Тестирование и линтеры
    make test
    make lint

## Описание решения
Для «Hello world!» использованы макросы `module_init` и `module_exit` и `pr_info`. Для символьного устройства применены `alloc_chrdev_region`, `cdev_init`/`cdev_add`, `class_create`/`device_create` и блокировка `rwlock_t` (`read_lock`/`read_unlock` при чтении и `write_lock`/`write_unlock` при записи), позволяющая нескольким читателям работать параллельно, а писателю эксклюзивно заменять строку.

## Результаты
Модули успешно собираются, загружаются и выгружаются (`dmesg` фиксирует сообщения инициализации и выгрузки), чтение и запись в `/dev/rwlock_str_dev` заменяют строку без гонок данных, тесты `make test` и проверки `make lint` проходят.

## Известные ограничения
Запись всегда начинается с начала строки (без поддержки произвольного `lseek` на запись); максимальная длина строки ограничена `STR_DEV_MAX_LEN` (255 символов).