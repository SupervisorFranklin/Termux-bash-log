#define _GNU_SOURCE
#include "cmdlog.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

static void extract_base(const char *cmd, char *base, size_t n) {
    const char *c = cmd;
    while (*c && isspace((unsigned char)*c)) c++;
    char first[64] = {0};
    sscanf(c, "%63s", first);
    const char *b = strrchr(first, '/');
    b = b ? b + 1 : first;
    snprintf(base, n, "%s", b);
}

/* 检测未被引号包裹的 > 文件重定向；排除 >& 和 >>& */
static int has_write_redirect(const char *cmd) {
    int in_s = 0, in_d = 0;
    for (const char *p = cmd; *p; p++) {
        if (*p == '\'' && !in_d) in_s = !in_s;
        else if (*p == '"' && !in_s) in_d = !in_d;
        else if (*p == '>' && !in_s && !in_d) {
            const char *n = p + 1;
            if (*n == '>') n++;
            while (*n && isspace((unsigned char)*n)) n++;
            if (*n == '&') continue;
            if (*n) return 1;
        }
    }
    return 0;
}

static int has_pipe(const char *cmd) {
    int in_s = 0, in_d = 0;
    for (const char *p = cmd; *p; p++) {
        if (*p == '\'' && !in_d) in_s = !in_s;
        else if (*p == '"' && !in_s) in_d = !in_d;
        else if (*p == '|' && !in_s && !in_d) return 1;
    }
    return 0;
}

int analyze_is_simple_command(const char *cmd) {
    static const char *bad = ";|&$`(){}<>\\\"'";
    for (const char *p = cmd; *p; p++)
        if (strchr(bad, *p)) return 0;
    return 1;
}

typedef struct { const char *name; const char *action; } entry_t;

static const entry_t CMD_TABLE[] = {
    {"ls","displayed directory contents"},
    {"dir","displayed directory contents"},
    {"ll","displayed directory contents"},
    {"la","displayed directory contents"},
    {"tree","displayed directory tree"},
    {"cat","displayed file contents"},
    {"less","displayed file contents"},
    {"more","displayed file contents"},
    {"head","displayed file contents"},
    {"tail","displayed file contents"},
    {"bat","displayed file contents"},
    {"touch","created or updated file"},
    {"mkdir","created directory"},
    {"rm","removed file or directory"},
    {"rmdir","removed directory"},
    {"unlink","removed file"},
    {"mv","moved or renamed file"},
    {"cp","copied file"},
    {"ln","created link"},
    {"cd","changed directory"},
    {"pushd","changed directory"},
    {"popd","changed directory"},
    {"pwd","printed working directory"},
    {"echo","printed text"},
    {"printf","printed text"},
    {"nano","edited file"},
    {"vim","edited file"},
    {"vi","edited file"},
    {"ed","edited file"},
    {"emacs","edited file"},
    {"micro","edited file"},
    {"grep","searched text"},
    {"egrep","searched text"},
    {"rg","searched text"},
    {"find","searched files"},
    {"locate","searched files"},
    {"chmod","changed file permissions"},
    {"chown","changed file ownership"},
    {"chgrp","changed file ownership"},
    {"ps","listed processes"},
    {"top","listed processes"},
    {"htop","listed processes"},
    {"kill","sent signal to process"},
    {"pkill","sent signal to process"},
    {"git","ran git command"},
    {"pkg","managed packages"},
    {"apt","managed packages"},
    {"apt-get","managed packages"},
    {"pip","managed packages"},
    {"npm","managed packages"},
    {"wget","downloaded content"},
    {"curl","downloaded content"},
    {"ssh","ran remote shell command"},
    {"scp","transferred files over network"},
    {"sftp","ran remote shell command"},
    {"tar","archived or extracted files"},
    {"zip","archived files"},
    {"unzip","extracted files"},
    {"gzip","compressed files"},
    {"gunzip","decompressed files"},
    {"which","located executable"},
    {"whereis","located executable"},
    {"type","located executable"},
    {"man","displayed manual"},
    {"help","displayed manual"},
    {"history","displayed command history"},
    {"exit","exited shell"},
    {"logout","exited shell"},
    {"clear","cleared terminal"},
    {"reset","reset terminal"},
    {"termux-setup-storage","set up Termux storage access"},
    {NULL, NULL}
};

void analyze_command(const char *cmd, cmdlog_analysis_t *res) {
    memset(res, 0, sizeof *res);
    extract_base(cmd, res->base, sizeof res->base);
    res->is_write_redirect = has_write_redirect(cmd);

    if (res->is_write_redirect) {
        snprintf(res->action, sizeof res->action,
                 strstr(cmd, ">>") ? "appended output to file"
                                   : "redirected output to file");
        return;
    }

    for (int i = 0; CMD_TABLE[i].name; i++) {
        if (!strcmp(res->base, CMD_TABLE[i].name)) {
            snprintf(res->action, sizeof res->action, "%s", CMD_TABLE[i].action);
            return;
        }
    }

    if (has_pipe(cmd))
        snprintf(res->action, sizeof res->action, "piped command");
    else if (strchr(cmd, '&'))
        snprintf(res->action, sizeof res->action, "executed command in background");
    else
        snprintf(res->action, sizeof res->action, "executed command");
}
