#define _GNU_SOURCE
#include "cmdlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <time.h>
#include <sys/file.h>

static void json_escape(FILE *f, const char *s) {
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        switch (*p) {
            case '"':  fputs("\\\"", f); break;
            case '\\': fputs("\\\\", f); break;
            case '\b': fputs("\\b", f);  break;
            case '\f': fputs("\\f", f);  break;
            case '\n': fputs("\\n", f);  break;
            case '\r': fputs("\\r", f);  break;
            case '\t': fputs("\\t", f);  break;
            default:
                if (*p < 0x20) fprintf(f, "\\u%04x", *p);
                else fputc(*p, f);
        }
    }
    fputc('"', f);
}

static const char *get_user(void) {
    const char *u = getenv("USER");
    if (u && *u) return u;
    struct passwd *pw = getpwuid(getuid());
    return pw ? pw->pw_name : "unknown";
}

static const char *get_host(void) {
    static char host[256] = {0};
    if (!host[0]) {
        if (gethostname(host, sizeof host - 1) < 0)
            snprintf(host, sizeof host, "unknown");
    }
    return host;
}

static void emit_text(FILE *f, const cmdlog_config_t *cfg,
                      const char *cmd, const cmdlog_analysis_t *a,
                      int exit_code, const char *output, const char *ts) {
    fprintf(f, "CMD: %s", cmd);
    if (exit_code == 127) {
        fprintf(f, " | RESULT: unknown command (exit %d) | OUTPUT: %s",
                exit_code, (output && *output) ? output : "(no output)");
    } else {
        fprintf(f, " | ACTION: %s", a->action);
        if (exit_code != 0) fprintf(f, " | EXIT: %d", exit_code);
    }
    if (cfg->record_pwd) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof cwd)) fprintf(f, " | PWD: %s", cwd);
    }
    if (cfg->record_user) fprintf(f, " | USER: %s", get_user());
    if (cfg->record_host) fprintf(f, " | HOST: %s", get_host());
    if (cfg->record_pid)  fprintf(f, " | PID: %d", (int)getpid());
    fprintf(f, " | TIME: %s\n", ts);
}

static void emit_json(FILE *f, const cmdlog_config_t *cfg,
                      const char *cmd, const cmdlog_analysis_t *a,
                      int exit_code, const char *output, const char *ts) {
    fputc('{', f);
    fputs("\"cmd\":", f); json_escape(f, cmd);
    fprintf(f, ",\"exit\":%d", exit_code);
    if (exit_code == 127) {
        fputs(",\"result\":", f); json_escape(f, "unknown command");
        fputs(",\"output\":", f); json_escape(f, (output && *output) ? output : "(no output)");
    } else {
        fputs(",\"action\":", f); json_escape(f, a->action);
    }
    if (cfg->record_pwd) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof cwd)) { fputs(",\"pwd\":", f); json_escape(f, cwd); }
    }
    if (cfg->record_user) { fputs(",\"user\":", f); json_escape(f, get_user()); }
    if (cfg->record_host) { fputs(",\"host\":", f); json_escape(f, get_host()); }
    if (cfg->record_pid)  fprintf(f, ",\"pid\":%d", (int)getpid());
    fputs(",\"time\":", f); json_escape(f, ts);
    fputs("}\n", f);
}

int log_write(const cmdlog_config_t *cfg,
              const char *cmd, const cmdlog_analysis_t *a,
              int exit_code, const char *output) {
    if (cfg->max_log_size > 0) {
        long sz = util_file_size(cfg->log_path);
        if (sz >= 0 && (size_t)sz >= cfg->max_log_size)
            util_rotate_log(cfg->log_path, cfg->rotate_keep);
    }

    char ts[64];
    util_timestamp(ts, sizeof ts, 1);

    FILE *f = fopen(cfg->log_path, "a");
    if (!f) return -1;

    flock(fileno(f), LOCK_EX);
    if (cfg->format == CMDLOG_FORMAT_JSON)
        emit_json(f, cfg, cmd, a, exit_code, output, ts);
    else
        emit_text(f, cfg, cmd, a, exit_code, output, ts);
    fflush(f);
    flock(fileno(f), LOCK_UN);
    fclose(f);
    return 0;
}
