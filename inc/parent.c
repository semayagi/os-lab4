/*
stdin -> parent -> child1 -> child2 -> parent -> stdout
                   UPPER     пробел -> _

Строка лежит в общем файле, отображённом в память (mmap).
Процессы по очереди меняют её и передают друг другу сигнал SIGUSR1.
*/
#define _POSIX_C_SOURCE 200809L

#include "fileMapping.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    // Блокируем сигналы до fork. Дети унаследуют маску, поэтому SIGUSR1,
    // пришедший раньше времени, не убьёт процесс, а подождёт sigwait.
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    sigaddset(&set, SIGCHLD); // приходит, если какой-то ребёнок завершился
    if (sigprocmask(SIG_BLOCK, &set, NULL) == -1)
    {
        perror("sigprocmask");
        return 1;
    }

    char fname[64];
    sprintf(fname, "/tmp/lab4_%d", getpid());

    FileMapping *mapping = fileMappingCreate(fname, sizeof(SharedData));
    if (mapping == NULL)
        return 1;
    SharedData *shared = fileMappingGetPointer(mapping);
    shared->finished = 0;

    // child2 запускаем первым, потому что child1 нужно знать его pid
    pid_t child2 = fork();
    if (child2 == -1)
    {
        perror("fork");
        fileMappingClose(mapping);
        unlink(fname);
        return 1;
    }
    if (child2 == 0)
    {
        execl("./child2", "child2", fname, NULL);
        perror("execl child2"); // сюда попадём, только если execl не сработал
        exit(1);
    }

    char child2Pid[16];
    sprintf(child2Pid, "%d", child2);

    pid_t child1 = fork();
    if (child1 == -1)
    {
        perror("fork");
        kill(child2, SIGTERM);
        waitpid(child2, NULL, 0);
        fileMappingClose(mapping);
        unlink(fname);
        return 1;
    }
    if (child1 == 0)
    {
        execl("./child1", "child1", fname, child2Pid, NULL);
        perror("execl child1");
        exit(1);
    }

    fprintf(stderr, "parent pid=%d, child1 pid=%d, child2 pid=%d, файл %s\n",
            getpid(), child1, child2, fname);

    int error = 0;
    // fgets пишет строку сразу в общую память
    while (fgets(shared->data, BUF_SIZE, stdin) != NULL)
    {
        kill(child1, SIGUSR1); // строка готова, отдаём её child1

        int sig;
        sigwait(&set, &sig); // ждём, пока child2 вернёт обработанную строку
        if (sig == SIGCHLD)
        {
            // ребёнок умер, ответа не будет
            fprintf(stderr, "Ошибка: дочерний процесс завершился\n");
            error = 1;
            break;
        }

        printf("%s", shared->data);
        fflush(stdout);
    }

    if (error)
    {
        kill(child1, SIGTERM);
        kill(child2, SIGTERM);
    }
    else
    {
        // ввод закончился: ставим флаг, child1 сам передаст его child2
        shared->finished = 1;
        kill(child1, SIGUSR1);
    }

    int status;
    waitpid(child1, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        fprintf(stderr, "child1 завершился с ошибкой\n");
        error = 1;
        kill(child2, SIGTERM); // иначе child2 будет ждать сигнала вечно
    }
    waitpid(child2, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        fprintf(stderr, "child2 завершился с ошибкой\n");
        error = 1;
    }

    fileMappingClose(mapping);
    unlink(fname);
    return error;
}
