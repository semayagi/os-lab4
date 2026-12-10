#define _POSIX_C_SOURCE 200809L

#include "shared.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

int blockSignals(int withSigchld)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SYNC_SIGNAL);
    if (withSigchld)
        sigaddset(&set, SIGCHLD);

    if (sigprocmask(SIG_BLOCK, &set, NULL) == -1)
    {
        perror("sigprocmask");
        return -1;
    }
    return 0;
}

int waitSyncSignal(void)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SYNC_SIGNAL);

    int sig;
    int err = sigwait(&set, &sig); /* спим, пока SYNC_SIGNAL не придёт */
    if (err != 0)
    {
        fprintf(stderr, "sigwait: %s\n", strerror(err));
        return -1;
    }
    return 0;
}

int sendSyncSignal(pid_t pid)
{
    if (kill(pid, SYNC_SIGNAL) == -1)
    {
        fprintf(stderr, "kill(%d, SIGUSR1): %s\n", (int)pid, strerror(errno));
        return -1;
    }
    return 0;
}
