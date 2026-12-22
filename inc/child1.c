#define _POSIX_C_SOURCE 200809L

#include "fileMapping.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        fprintf(stderr, "Использование: child1 <файл> <pid child2>\n");
        return 1;
    }
    pid_t child2 = atoi(argv[2]);

    FileMapping *mapping = fileMappingOpen(argv[1], sizeof(SharedData));
    if (mapping == NULL)
        return 1;
    SharedData *shared = fileMappingGetPointer(mapping);

    // SIGUSR1 уже заблокирован: маска досталась от parent через fork и exec
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);

    int sig;
    while (1)
    {
        sigwait(&set, &sig); // ждём, пока parent положит строку

        if (shared->finished)
            break;

        for (int i = 0; shared->data[i] != '\0'; i++)
        {
            if (shared->data[i] >= 'a' && shared->data[i] <= 'z')
                shared->data[i] = shared->data[i] - 'a' + 'A';
        }

        kill(child2, SIGUSR1); // дальше строку обрабатывает child2
    }

    kill(child2, SIGUSR1); // child2 увидит finished и тоже завершится
    fileMappingClose(mapping);
    return 0;
}
