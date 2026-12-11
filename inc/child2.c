#define _POSIX_C_SOURCE 200809L

#include "fileMapping.h"

#include <signal.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "Использование: child2 <файл>\n");
        return 1;
    }

    FileMapping *mapping = fileMappingOpen(argv[1], sizeof(SharedData));
    if (mapping == NULL)
        return 1;
    SharedData *shared = fileMappingGetPointer(mapping);

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);

    int sig;
    while (1)
    {
        sigwait(&set, &sig); // ждём строку от child1

        if (shared->finished)
            break;

        for (int i = 0; shared->data[i] != '\0'; i++)
        {
            if (shared->data[i] == ' ' || shared->data[i] == '\t')
                shared->data[i] = '_';
        }

        kill(getppid(), SIGUSR1); // возвращаем строку parent
    }

    fileMappingClose(mapping);
    return 0;
}
