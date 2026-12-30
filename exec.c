#define _GNU_SOURCE
#include "cmdlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int exec_run_and_capture(const char *cmd, char *out, size_t n, int timeout_sec) {
    if (!cmd || !*cmd || n == 0) return -1;
    out[0] = 0;

    int pipefd[2];
    if (pipe(pipefd) < 0) return -1;

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]); close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);
        execlp("bash", "bash", "-c", cmd, (char *)NULL);
        execlp("sh",   "sh",   "-c", cmd, (char *)NULL);
        _exit(127);
    }

    close(pipefd[1]);

    size_t total = 0;
    double deadline = timeout_sec > 0 ? now_sec() + timeout_sec : 0;
    int timed_out = 0;

    while (1) {
        int timeout_ms = -1;
        if (deadline > 0) {
            double remain = deadline - now_sec();
            if (remain <= 0) { timed_out = 1; break; }
            timeout_ms = (int)(remain * 1000);
        }
        struct pollfd pfd = { pipefd[0], POLLIN, 0 };
        int pr = poll(&pfd, 1, timeout_ms);
        if (pr < 0) { if (errno == EINTR) continue; break; }
        if (pr == 0) { timed_out = 1; break; }

        ssize_t r = read(pipefd[0], out + total, n - 1 - total);
        if (r <= 0) break;
        total += (size_t)r;
        if (total >= n - 1) break;
    }

    close(pipefd[0]);

    if (timed_out) {
        kill(pid, SIGTERM);
        usleep(100 * 1000);
        kill(pid, SIGKILL);
    }

    int status;
    waitpid(pid, &status, 0);
    out[total] = 0;

    /* 折叠换行/制表符 */
    for (size_t i = 0; i < total; i++)
        if (out[i] == '\n' || out[i] == '\r' || out[i] == '\t') out[i] = ' ';

    size_t start = 0;
    while (start < total && isspace((unsigned char)out[start])) start++;
    while (total > 0 && isspace((unsigned char)out[total - 1])) total--;
    if (start > 0 && total > start) memmove(out, out + start, total - start);
    if (total > start) out[total - start] = 0;
    else out[0] = 0;

    return timed_out ? 1 : 0;
}
