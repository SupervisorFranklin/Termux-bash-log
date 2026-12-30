#ifndef CMDLOG_H
#define CMDLOG_H

#include <stddef.h>
#include <stdio.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#define CMDLOG_MAX_CMD       4096
#define CMDLOG_MAX_OUT       8192
#define CMDLOG_MAX_HIST      8192
#define CMDLOG_MAX_IGNORE    32
#define CMDLOG_IGNORE_LEN    32
#define CMDLOG_MAX_WHITELIST 64
#define CMDLOG_WHITELIST_LEN 32

typedef enum {
    CMDLOG_FORMAT_TEXT = 0,
    CMDLOG_FORMAT_JSON = 1
} cmdlog_format_t;

typedef enum {
    CMDLOG_REEXEC_OFF       = 0,
    CMDLOG_REEXEC_SIMPLE    = 1, /* 原版行为：无 shell 元字符就重执行 */
    CMDLOG_REEXEC_WHITELIST = 2  /* 仅白名单内重执行（推荐） */
} cmdlog_reexec_t;

typedef struct {
    char log_path[PATH_MAX];
    char state_path[PATH_MAX];
    char config_path[PATH_MAX];

    cmdlog_format_t format;
    cmdlog_reexec_t reexec;
    size_t max_log_size;    /* 0 = 不轮转 */
    int    rotate_keep;
    int    record_pwd;
    int    record_user;
    int    record_host;
    int    record_pid;
    int    max_out_bytes;

    char ignore[CMDLOG_MAX_IGNORE][CMDLOG_IGNORE_LEN];
    int  ignore_count;
    char whitelist[CMDLOG_MAX_WHITELIST][CMDLOG_WHITELIST_LEN];
    int  whitelist_count;
} cmdlog_config_t;

typedef struct {
    char base[64];
    char action[256];
    int  is_write_redirect;
    int  is_sensitive;
} cmdlog_analysis_t;

/* util.c */
void  util_trim(char *s);
void  util_safe_strncat(char *dst, size_t dstsz, const char *src);
void  util_timestamp(char *buf, size_t n, int with_seconds);
char *util_read_line_file(const char *path, size_t max);
int   util_write_line_atomic(const char *path, const char *line);
long  util_file_size(const char *path);
int   util_rotate_log(const char *path, int keep);
int   util_parse_size(const char *s, size_t *out);

/* config.c */
void  config_init(cmdlog_config_t *cfg);
void  config_load(cmdlog_config_t *cfg);
int   config_is_ignored(const cmdlog_config_t *cfg, const char *base);
int   config_is_whitelisted(const cmdlog_config_t *cfg, const char *base);
void  config_expand_path(const char *in, char *out, size_t n);

/* analyze.c */
void  analyze_command(const char *cmd, cmdlog_analysis_t *res);
int   analyze_is_simple_command(const char *cmd);

/* exec.c */
int   exec_run_and_capture(const char *cmd, char *out, size_t n, int timeout_sec);

/* log.c */
int   log_write(const cmdlog_config_t *cfg,
                const char *cmd, const cmdlog_analysis_t *a,
                int exit_code, const char *output);

#endif
