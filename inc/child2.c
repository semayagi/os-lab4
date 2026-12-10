/*
 * child2: заменяет пробельные символы в общем буфере на '_'
 * и возвращает эстафету родителю.
 * Запуск (делает parent): ./child2 <файл-отображение>
 */
#define _POSIX_C_SOURCE 200809L

#include "fileMapping.h"
#include "shared.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "Использование: %s <файл>\n", argv[0]);
        return EXIT_FAILURE;
    }

    pid_t parentPid = getppid();

    if (blockSignals(0) == -1)
        return EXIT_FAILURE;

    FileMapping *mapping = fileMappingOpen(argv[1]);
    if (mapping == NULL)
        return EXIT_FAILURE;
    if (fileMappingGetSize(mapping) < sizeof(SharedBlock))
    {
        fprintf(stderr, "child2: файл меньше SharedBlock\n");
        fileMappingClose(mapping);
        return EXIT_FAILURE;
    }
    SharedBlock *block = fileMappingGetPointer(mapping);

    fprintf(stderr, "[child2 pid=%d] запущен\n", (int)getpid());

    int status = EXIT_SUCCESS;
    for (;;)
    {
        if (waitSyncSignal() == -1)
        {
            status = EXIT_FAILURE;
            break;
        }

        if (block->finished)
            break; /* parent дождётся нас через waitpid() */

        for (size_t i = 0; i < block->length; ++i)
            if (isspace((unsigned char)block->data[i]))
                block->data[i] = '_';
        fprintf(stderr, "[child2 pid=%d] пробелы -> '_', %zu байт\n", (int)getpid(), block->length);

        if (sendSyncSignal(parentPid) == -1)
        {
            status = EXIT_FAILURE;
            break;
        }
    }

    if (fileMappingClose(mapping) == -1)
        status = EXIT_FAILURE;
    return status;
}
