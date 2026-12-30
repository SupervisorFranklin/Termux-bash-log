#define _GNU_SOURCE
#include "cmdlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>

static void usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s <exit_code> <history_line>\n"
        "Call from bash PROMPT_COMMAND:\n"
        "  PROMPT_COMMAND='HISTTIMEFORMAT= cmdlog $? \"$(history 1)\"'\n"
        "\n"
        "Environment:\n"
        "  SHELL_LOG_FILE      log path (default ~/shell.log)\n"
        "  SHELL_LOG_STATE     state path (default ~/.shell.log.state)\n"
        "  SHELL_LOG_CONFIG    config path (default ~/.config/cmdlog/config)\n"
        "  SHELL_LOG_FORMAT    text|json\n"
        "  SHELL_LOG_REEXEC    off|simple|whitelist\n"
        "  SHELL_LOG_MAX_SIZE  rotate size, e.g. 10M (0=off)\n",
        prog);
}

static void parse_history(const char *hist, char *cmd, size_t n) {
    const char *p = hist;
    while (*p && isspace((unsigned char)*p)) p++;
    while (*p && isdigit((unsigned char)*p)) p++;
    while (*p && isspace((unsigned char)*p)) p++;
    snprintf(cmd, n, "%s", p);
    util_trim(cmd);
    for (char *q = cmd; *q; q++)
        if (*q == '\n' || *q == '\r') *q = ' ';
}

int main(int argc, char **argv) {
    if (argc < 3) { usage(argv[0]); return 2; }

    cmdlog_config_t cfg;
    config_init(&cfg);
    config_load(&cfg);

    int exit_code = atoi(argv[1]);

    char hist[CMDLOG_MAX_HIST] = {0};
    for (int i = 2; i < argc; i++) {
        if (i > 2) util_safe_strncat(hist, sizeof hist, " ");
        util_safe_strncat(hist, sizeof hist, argv[i]);
    }

    /* 去重：比较完整 history 行（含行号，因此两次 ls 行号不同不会误去重） */
    char *last = util_read_line_file(cfg.state_path, CMDLOG_MAX_HIST);
    if (last) {
        int same = (strcmp(last, hist) == 0);
        free(last);
        if (same) return 0;
    }

    char cmd[CMDLOG_MAX_CMD] = {0};
    parse_history(hist, cmd, sizeof cmd);
    if (!*cmd) return 0;

    util_write_line_atomic(cfg.state_path, hist);

    cmdlog_analysis_t a;
    analyze_command(cmd, &a);

    if (config_is_ignored(&cfg, a.base)) return 0;

    char output[CMDLOG_MAX_OUT] = {0};
    size_t out_cap = cfg.max_out_bytes > 0 ? (size_t)cfg.max_out_bytes : CMDLOG_MAX_OUT;
    if (out_cap > CMDLOG_MAX_OUT) out_cap = CMDLOG_MAX_OUT;

    if (exit_code == 127) {
        int do_reexec = 0;
        switch (cfg.reexec) {
            case CMDLOG_REEXEC_OFF:
                do_reexec = 0; break;
            case CMDLOG_REEXEC_SIMPLE:
                do_reexec = analyze_is_simple_command(cmd); break;
            case CMDLOG_REEXEC_WHITELIST:
                do_reexec = analyze_is_simple_command(cmd) &&
                            config_is_whitelisted(&cfg, a.base); break;
        }
        if (do_reexec) {
            int rc = exec_run_and_capture(cmd, output, out_cap, 5);
            if (rc == 1) util_safe_strncat(output, out_cap, " [timed out]");
        } else {
            snprintf(output, out_cap, "(skipped re-exec: %s)",
                cfg.reexec == CMDLOG_REEXEC_WHITELIST
                    ? "not whitelisted"
                    : "command contains shell metacharacters");
        }
    }

    /* 日志写入失败不影响用户 $? */
    (void)log_write(&cfg, cmd, &a, exit_code, output);
    return 0;
}
