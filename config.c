#define _GNU_SOURCE
#include "cmdlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

void config_expand_path(const char *in, char *out, size_t n) {
    if (!in || !*in) { out[0] = 0; return; }
    if (in[0] == '~' && (in[1] == '/' || in[1] == 0)) {
        const char *home = getenv("HOME");
        if (!home) home = ".";
        snprintf(out, n, "%s%s", home, in + 1);
    } else {
        snprintf(out, n, "%s", in);
    }
}

void config_init(cmdlog_config_t *cfg) {
    memset(cfg, 0, sizeof *cfg);
    const char *home = getenv("HOME");
    if (!home) home = ".";

    snprintf(cfg->log_path, sizeof cfg->log_path, "%s/shell.log", home);
    snprintf(cfg->state_path, sizeof cfg->state_path, "%s/.shell.log.state", home);
    snprintf(cfg->config_path, sizeof cfg->config_path, "%s/.config/cmdlog/config", home);

    cfg->format        = CMDLOG_FORMAT_TEXT;
    cfg->reexec        = CMDLOG_REEXEC_SIMPLE;  /* 兼容原版 */
    cfg->max_log_size  = 0;
    cfg->rotate_keep   = 3;
    cfg->record_pwd    = 1;
    cfg->record_user   = 1;
    cfg->record_host   = 1;
    cfg->record_pid    = 1;
    cfg->max_out_bytes = CMDLOG_MAX_OUT;
    cfg->ignore_count    = 0;
    cfg->whitelist_count = 0;
}

static void parse_ignore_list(char *val, cmdlog_config_t *cfg) {
    char *tok = strtok(val, ",");
    while (tok && cfg->ignore_count < CMDLOG_MAX_IGNORE) {
        util_trim(tok);
        if (*tok) {
            strncpy(cfg->ignore[cfg->ignore_count], tok, CMDLOG_IGNORE_LEN - 1);
            cfg->ignore[cfg->ignore_count][CMDLOG_IGNORE_LEN - 1] = 0;
            cfg->ignore_count++;
        }
        tok = strtok(NULL, ",");
    }
}

static void parse_whitelist(char *val, cmdlog_config_t *cfg) {
    char *tok = strtok(val, ",");
    while (tok && cfg->whitelist_count < CMDLOG_MAX_WHITELIST) {
        util_trim(tok);
        if (*tok) {
            strncpy(cfg->whitelist[cfg->whitelist_count], tok, CMDLOG_WHITELIST_LEN - 1);
            cfg->whitelist[cfg->whitelist_count][CMDLOG_WHITELIST_LEN - 1] = 0;
            cfg->whitelist_count++;
        }
        tok = strtok(NULL, ",");
    }
}

static void parse_line(cmdlog_config_t *cfg, const char *line) {
    char buf[4096];
    snprintf(buf, sizeof buf, "%s", line);
    char *p = buf;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p == '#' || *p == 0) return;

    char *eq = strchr(p, '=');
    if (!eq) return;
    *eq = 0;
    char *key = p, *val = eq + 1;
    util_trim(key);
    util_trim(val);

    if      (!strcmp(key, "log_file"))   config_expand_path(val, cfg->log_path, sizeof cfg->log_path);
    else if (!strcmp(key, "state_file")) config_expand_path(val, cfg->state_path, sizeof cfg->state_path);
    else if (!strcmp(key, "format")) {
        cfg->format = !strcmp(val, "json") ? CMDLOG_FORMAT_JSON : CMDLOG_FORMAT_TEXT;
    } else if (!strcmp(key, "reexec")) {
        if      (!strcmp(val, "off"))       cfg->reexec = CMDLOG_REEXEC_OFF;
        else if (!strcmp(val, "simple"))    cfg->reexec = CMDLOG_REEXEC_SIMPLE;
        else if (!strcmp(val, "whitelist")) cfg->reexec = CMDLOG_REEXEC_WHITELIST;
    } else if (!strcmp(key, "max_size")) {
        size_t sz; if (util_parse_size(val, &sz) == 0) cfg->max_log_size = sz;
    } else if (!strcmp(key, "rotate_keep")) cfg->rotate_keep = atoi(val);
    else if (!strcmp(key, "record_pwd"))    cfg->record_pwd    = atoi(val);
    else if (!strcmp(key, "record_user"))   cfg->record_user   = atoi(val);
    else if (!strcmp(key, "record_host"))   cfg->record_host   = atoi(val);
    else if (!strcmp(key, "record_pid"))    cfg->record_pid    = atoi(val);
    else if (!strcmp(key, "max_out_bytes")) {
        size_t sz;
        if (util_parse_size(val, &sz) == 0 && sz > 0 && sz <= CMDLOG_MAX_OUT)
            cfg->max_out_bytes = (int)sz;
    } else if (!strcmp(key, "ignore"))    parse_ignore_list(val, cfg);
    else if (!strcmp(key, "whitelist"))   parse_whitelist(val, cfg);
}

void config_load(cmdlog_config_t *cfg) {
    const char *cfgenv = getenv("SHELL_LOG_CONFIG");
    if (cfgenv && *cfgenv) {
        config_expand_path(cfgenv, cfg->config_path, sizeof cfg->config_path);
    }

    FILE *f = fopen(cfg->config_path, "r");
    if (f) {
        char line[4096];
        while (fgets(line, sizeof line, f)) {
            char *nl = strchr(line, '\n');
            if (nl) *nl = 0;
            parse_line(cfg, line);
        }
        fclose(f);
    }

    /* 环境变量最高优先级 */
    const char *env;
    if ((env = getenv("SHELL_LOG_FILE")) && *env)
        config_expand_path(env, cfg->log_path, sizeof cfg->log_path);
    if ((env = getenv("SHELL_LOG_STATE")) && *env)
        config_expand_path(env, cfg->state_path, sizeof cfg->state_path);
    if ((env = getenv("SHELL_LOG_FORMAT")) && *env)
        cfg->format = !strcmp(env, "json") ? CMDLOG_FORMAT_JSON : CMDLOG_FORMAT_TEXT;
    if ((env = getenv("SHELL_LOG_MAX_SIZE")) && *env) {
        size_t sz; if (util_parse_size(env, &sz) == 0) cfg->max_log_size = sz;
    }
    if ((env = getenv("SHELL_LOG_REEXEC")) && *env) {
        if      (!strcmp(env, "off"))       cfg->reexec = CMDLOG_REEXEC_OFF;
        else if (!strcmp(env, "simple"))    cfg->reexec = CMDLOG_REEXEC_SIMPLE;
        else if (!strcmp(env, "whitelist")) cfg->reexec = CMDLOG_REEXEC_WHITELIST;
    }
}

int config_is_ignored(const cmdlog_config_t *cfg, const char *base) {
    for (int i = 0; i < cfg->ignore_count; i++)
        if (!strcmp(cfg->ignore[i], base)) return 1;
    return 0;
}

int config_is_whitelisted(const cmdlog_config_t *cfg, const char *base) {
    for (int i = 0; i < cfg->whitelist_count; i++)
        if (!strcmp(cfg->whitelist[i], base)) return 1;
    return 0;
}
