# Лабораторная работа №3. Процессы и потоки

**Студент:** Алейников К. А., ИВ-422  
## Задание
Шесть программ: (1) fork с выводом pid/ppid и статуса потомка; (2) дерево
процессов 1–5; (3) аналог bash (выход по `exit`); (4) 5 потоков с выводом id;
(5) гонка данных на общем счётчике; (6) тот же счётчик с `pthread_mutex`,
`pthread_spin_lock`, `pthread_rwlock`.

## Окружение
Linux, gcc 13, make, pthreads (POSIX.1-2008). Для линтеров: cppcheck,
clang-tidy, для форматирования: clang-format.

## Сборка и запуск
    make build
    ./build/task1_fork
    ./build/task2_tree
    ./build/task3_shell
    ./build/task4_threads
    ./build/task5_race
    ./build/task6_sync

## Тестирование и линтеры
    make test
    make lint
    make format-check

## Описание решения
- `fork` + `waitpid` обёрнуты в `spawn_child` / `wait_for_child`
  (`src/process_utils.c`); статус берётся через `WIFEXITED`/`WIFSIGNALED`.
- Интерпретатор: `fgets` → `strtok_r` → `fork` → `execvp` в потомке →
  `waitpid` в родителе. Это единственный способ запустить произвольную
  программу, не заменив сам интерпретатор.
- Перед `fork` вызывается `fflush`, чтобы буфер stdout не дублировался в потомке.
- Счётчик в задании 5 объявлен `volatile`, иначе компилятор при `-O2` может
  свернуть цикл и скрыть гонку.
- rwlock используется в режиме записи (`wrlock`), так как поток изменяет счётчик.

## Результаты
build/task1_fork 
parent: pid=59422 ppid=4763
child: pid=59423 ppid=59422
parent: child 59423 exited with status 42

ppid потомка  равен pid родителя, статус 42 дошёл до родителя. Всё верно.

build/task2_tree 
main: pid=59641 ppid=4763
process1: pid=59642 ppid=59641
process2: pid=59643 ppid=59641
process3: pid=59644 ppid=59642
process4: pid=59645 ppid=59642
process5: pid=59646 ppid=59643

build/task3_shell
myshell> echo hello_world
hello_world
myshell> foo
foo: No such file or directory
myshell> sleep 3
myshell> exit


build/task4_threads 
thread 0: id=140646421624512
thread 1: id=140646413231808
thread 2: id=140646287406784
thread 3: id=140646404839104
thread 4: id=140646396446400

build/task5_race 
expected: 4000000
actual:   1485065

build/task6_sync 
expected: 4000000
pthread_mutex      actual: 4000000, time: 0.105 s
pthread_spin_lock  actual: 4000000, time: 0.125 s
pthread_rwlock     actual: 4000000, time: 0.249 s

Гонка без синхронизации теряет большую часть инкрементов (в моём запуске потеряно около 63%), все три примитива восстанавливают корректность, при этом rwlock примерно вдвое медленнее mutex, потому что для простой записи его дополнительные возможности не нужны.    

## Известные ограничения
Строка в интерпретаторе ограничена 1024 символами и 63 аргументами; кавычки,
пайпы и перенаправления не поддерживаются.