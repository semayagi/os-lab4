# Лабораторная работа по ОС №4 — File mapping

Вариант 11 (группа 3 из ЛР2): child1 переводит строки в верхний регистр,
child2 заменяет пробельные символы на `_`, parent выводит результат.

Обмен данными — через файл, отображённый в память (`mmap`, `MAP_SHARED`)
всеми тремя процессами. Очерёдность доступа — сигнал `SIGUSR1` по кругу:
`parent → child1 → child2 → parent`.

## Файлы

- `inc/parent.c` — создаёт файл-отображение, запускает детей, читает stdin построчно.
- `inc/child1.c`, `inc/child2.c` — обработчики строк.
- `inc/fileMapping.c/.h` — обёртка над `open`/`ftruncate`/`mmap`/`munmap`.
- `inc/shared.c/.h` — структура общего буфера и работа с сигналами.

## Сборка и запуск

```bash
cmake -S . -B build
cmake --build build
cd build
./parent
```

Запускать из `build/`: parent ищет `./child1` и `./child2` в текущем каталоге.
Выход — Ctrl+D (EOF). Логи с PID пишутся в stderr, результат — в stdout:

```bash
./parent 2>/dev/null
```

## Трассировка

```bash
strace -f -e trace=openat,ftruncate,mmap,clone,execve,kill,rt_sigtimedwait,wait4,unlink ./parent
```
