#pragma once
/*
 * Общие для parent, child1 и child2 определения.
 *
 * Все три процесса отображают в память (mmap, MAP_SHARED) один и тот же
 * файл. Его содержимое — структура SharedBlock. Изменение байта в одном
 * процессе сразу видно в других: страницы физической памяти общие.
 *
 * Очерёдность доступа к буферу задаётся сигналом SYNC_SIGNAL (эстафета):
 *   parent --SIGUSR1--> child1 --SIGUSR1--> child2 --SIGUSR1--> parent
 * В каждый момент буфером владеет ровно один процесс, поэтому гонок нет.
 */
#include <signal.h>
#include <stddef.h>
#include <sys/types.h>

#define SYNC_SIGNAL SIGUSR1

/* Размер порции данных. Длинная строка передаётся несколькими порциями. */
#define CHUNK_SIZE 4096

typedef struct SharedBlock
{
    int finished;           /* 1 — данных больше не будет, процессам пора завершаться */
    size_t length;          /* сколько байт в data сейчас занято */
    char data[CHUNK_SIZE];  /* сама порция строки (без '\n') */
} SharedBlock;

/* Блокирует SYNC_SIGNAL (и при необходимости SIGCHLD), чтобы сигнал не
 * потерялся и не убил процесс, а ждал в очереди, пока его не заберёт sigwait.
 * Маска блокировки наследуется через fork() и сохраняется после execv(). */
int blockSignals(int withSigchld);

/* Ждёт SYNC_SIGNAL. Возвращает 0 при успехе, -1 при ошибке. */
int waitSyncSignal(void);

/* Отправляет SYNC_SIGNAL процессу pid. Возвращает 0 или -1. */
int sendSyncSignal(pid_t pid);
