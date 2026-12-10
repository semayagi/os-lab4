/*
 * child1: переводит порцию в общем буфере в верхний регистр
 * и передаёт эстафету child2.
 * Запуск (делает parent): ./child1 <файл-отображение> <pid child2>
 */
#define _POSIX_C_SOURCE 200809L

#include "fileMapping.h"
#include "shared.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        fprintf(stderr, "Использование: %s <файл> <pid child2>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *end;
    errno = 0;
    long child2Pid = strtol(argv[2], &end, 10);
    if (errno != 0 || *end != '\0' || child2Pid <= 0)
    {
        fprintf(stderr, "child1: некорректный pid child2: %s\n", argv[2]);
        return EXIT_FAILURE;
    }

    /* Сигнал уже заблокирован (маска унаследована от parent), повторяем на случай ручного запуска. */
    if (blockSignals(0) == -1)
        return EXIT_FAILURE;

    FileMapping *mapping = fileMappingOpen(argv[1]);
    if (mapping == NULL)
        return EXIT_FAILURE;
    if (fileMappingGetSize(mapping) < sizeof(SharedBlock))
    {
        fprintf(stderr, "child1: файл меньше SharedBlock\n");
        fileMappingClose(mapping);
        return EXIT_FAILURE;
    }
    SharedBlock *block = fileMappingGetPointer(mapping);

    fprintf(stderr, "[child1 pid=%d] запущен\n", (int)getpid());

    int status = EXIT_SUCCESS;
    for (;;)
    {
        if (waitSyncSignal() == -1)
        {
            status = EXIT_FAILURE;
            break;
        }

        if (block->finished)
        {
            /* Передаём команду завершения дальше по цепочке. */
            if (sendSyncSignal((pid_t)child2Pid) == -1)
                status = EXIT_FAILURE;
            break;
        }

        for (size_t i = 0; i < block->length; ++i)
            block->data[i] = (char)toupper((unsigned char)block->data[i]);
        fprintf(stderr, "[child1 pid=%d] верхний регистр, %zu байт\n", (int)getpid(), block->length);

        if (sendSyncSignal((pid_t)child2Pid) == -1)
        {
            status = EXIT_FAILURE;
            break;
        }
    }

    if (fileMappingClose(mapping) == -1)
        status = EXIT_FAILURE;
    return status;
}
