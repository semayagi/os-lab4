/*
 * Лабораторная работа №4, вариант 11 (группа 3 из ЛР2), обмен через file mapping.
 *
 *   stdin -> parent --(общий буфер в mmap-файле)--> child1 -> child2 -> parent -> stdout
 *                                                  UPPER     пробел -> '_'
 *
 * Данные не копируются между процессами: все трое отображают один файл
 * (mmap, MAP_SHARED) и правят одни и те же байты по очереди.
 * Очередь задаётся сигналом SIGUSR1 (см. shared.h).
 */
#define _GNU_SOURCE /* prctl(PR_SET_PDEATHSIG) — расширение Linux */

#include "fileMapping.h"
#include "shared.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* fork + execv. Возвращает pid ребёнка или -1. */
static pid_t spawnChild(char *const argv[], pid_t parentPid)
{
    pid_t pid = fork();
    if (pid == -1)
    {
        perror("fork");
        return -1;
    }

    if (pid == 0)
    {
        /* Код ребёнка (до execv). Если parent умрёт, ядро пришлёт нам SIGTERM —
         * иначе ребёнок вечно ждал бы сигнала в sigwait(). Настройка переживает execv. */
        if (prctl(PR_SET_PDEATHSIG, SIGTERM) == -1)
        {
            perror("prctl");
            _exit(EXIT_FAILURE);
        }
        if (getppid() != parentPid) /* parent успел умереть до prctl */
            _exit(EXIT_FAILURE);

        execv(argv[0], argv);
        /* Сюда попадаем, только если execv не смог запустить программу. */
        fprintf(stderr, "execv(%s): %s\n", argv[0], strerror(errno));
        _exit(EXIT_FAILURE); /* _exit, а не exit: не сбрасываем чужие буферы stdio */
    }

    return pid;
}

/* Ждёт, пока child2 вернёт эстафету (SIGUSR1). Если вместо этого пришёл
 * SIGCHLD — какой-то ребёнок умер, ждать бессмысленно (иначе зависли бы навсегда). */
static int waitForResult(void)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SYNC_SIGNAL);
    sigaddset(&set, SIGCHLD);

    int sig;
    int err = sigwait(&set, &sig);
    if (err != 0)
    {
        fprintf(stderr, "sigwait: %s\n", strerror(err));
        return -1;
    }
    if (sig == SIGCHLD)
    {
        fprintf(stderr, "parent: дочерний процесс неожиданно завершился\n");
        return -1;
    }
    return 0;
}

/* Прогоняет одну строку через child1 и child2 и печатает результат.
 * Строка длиннее буфера уходит несколькими порциями по CHUNK_SIZE байт. */
static int processLine(SharedBlock *block, const char *line, size_t length, pid_t child1)
{
    size_t offset = 0;
    do
    {
        size_t part = length - offset;
        if (part > CHUNK_SIZE)
            part = CHUNK_SIZE;

        memcpy(block->data, line + offset, part);
        block->length = part;

        if (sendSyncSignal(child1) == -1) /* буфер теперь принадлежит child1 */
            return -1;
        if (waitForResult() == -1) /* ...и вернётся к нам от child2 */
            return -1;

        if (fwrite(block->data, 1, block->length, stdout) != block->length)
        {
            perror("fwrite");
            return -1;
        }
        offset += part;
    } while (offset < length);

    if (putchar('\n') == EOF || fflush(stdout) == EOF)
    {
        perror("stdout");
        return -1;
    }
    return 0;
}

/* Основной цикл: читает строки до EOF, затем просит детей завершиться. */
static int runDialog(SharedBlock *block, pid_t child1)
{
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int result = 0;

    while ((length = getline(&line, &capacity, stdin)) != -1)
    {
        if (length > 0 && line[length - 1] == '\n')
            line[--length] = '\0'; /* перевод строки не обрабатываем, печатаем сами */

        if (processLine(block, line, (size_t)length, child1) == -1)
        {
            result = -1;
            break;
        }
    }
    if (result == 0 && ferror(stdin))
    {
        perror("getline");
        result = -1;
    }
    free(line);

    if (result == 0)
    {
        block->finished = 1;
        if (sendSyncSignal(child1) == -1)
            result = -1;
    }
    return result;
}

/* waitpid + разбор статуса. Без него ребёнок остался бы зомби. */
static int reapChild(pid_t pid, const char *name)
{
    int wstatus;
    if (waitpid(pid, &wstatus, 0) == -1)
    {
        fprintf(stderr, "waitpid(%s): %s\n", name, strerror(errno));
        return -1;
    }
    if (WIFEXITED(wstatus) && WEXITSTATUS(wstatus) == 0)
        return 0;

    if (WIFEXITED(wstatus))
        fprintf(stderr, "%s (pid %d) завершился с кодом %d\n", name, (int)pid, WEXITSTATUS(wstatus));
    else if (WIFSIGNALED(wstatus))
        fprintf(stderr, "%s (pid %d) убит сигналом %s\n", name, (int)pid, strsignal(WTERMSIG(wstatus)));
    return -1;
}

int main(void)
{
    pid_t parentPid = getpid();

    /* Блокируем ДО fork: дети унаследуют маску, и ранний сигнал не потеряется. */
    if (blockSignals(1) == -1)
        return EXIT_FAILURE;

    char path[64];
    snprintf(path, sizeof(path), "/tmp/os_lab4_%d.map", (int)parentPid);

    FileMapping *mapping = fileMappingCreate(path, sizeof(SharedBlock));
    if (mapping == NULL)
        return EXIT_FAILURE;
    SharedBlock *block = fileMappingGetPointer(mapping); /* finished = 0: ftruncate обнулил файл */

    int status = EXIT_SUCCESS;

    /* child2 создаём первым: child1 должен знать его pid, чтобы передавать эстафету. */
    char *child2Args[] = {"./child2", path, NULL};
    pid_t child2 = spawnChild(child2Args, parentPid);

    pid_t child1 = -1;
    char child2PidText[32];
    if (child2 != -1)
    {
        snprintf(child2PidText, sizeof(child2PidText), "%d", (int)child2);
        char *child1Args[] = {"./child1", path, child2PidText, NULL};
        child1 = spawnChild(child1Args, parentPid);
    }

    if (child1 != -1 && child2 != -1)
    {
        fprintf(stderr, "[parent pid=%d] child1 pid=%d, child2 pid=%d, общий файл %s\n"
                        "Вводите строки (Ctrl+D — завершение):\n",
                (int)parentPid, (int)child1, (int)child2, path);
        if (runDialog(block, child1) == -1)
            status = EXIT_FAILURE;
    }
    else
    {
        status = EXIT_FAILURE;
    }

    /* При ошибке детей уже не дождаться штатно — останавливаем их сами. */
    if (status == EXIT_FAILURE)
    {
        if (child1 > 0)
            kill(child1, SIGTERM);
        if (child2 > 0)
            kill(child2, SIGTERM);
    }
    if (child1 > 0 && reapChild(child1, "child1") == -1)
        status = EXIT_FAILURE;
    if (child2 > 0 && reapChild(child2, "child2") == -1)
        status = EXIT_FAILURE;

    if (fileMappingClose(mapping) == -1)
        status = EXIT_FAILURE;
    if (unlink(path) == -1) /* удаляем файл, чтобы не оставлять мусор в /tmp */
    {
        fprintf(stderr, "unlink(%s): %s\n", path, strerror(errno));
        status = EXIT_FAILURE;
    }
    return status;
}
