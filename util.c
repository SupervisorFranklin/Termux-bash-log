#define _GNU_SOURCE
#include "cmdlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

void util_trim(char *s) {
    if (!s) return;
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = 0;
}

void util_safe_strncat(char *dst, size_t dstsz, const char *src) {
    size_t l = strlen(dst);
    if (l >= dstsz - 1) return;
    strncat(dst, src, dstsz - 1 - l);
}

void util_timestamp(char *buf, size_t n, int with_seconds) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, n, with_seconds ? "%Y-%m-%d %H:%M:%S" : "%Y-%m-%d %H:%M", &tm);
}

char *util_read_line_file(const char *path, size_t max) {
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char *buf = malloc(max);
    if (!buf) { fclose(f); return NULL; }
    if (fgets(buf, (int)max, f) == NULL) {
        free(buf); fclose(f); return NULL;
    }
    fclose(f);
    buf[strcspn(buf, "\n")] = 0;
    return buf;
}

int util_write_line_atomic(const char *path, const char *line) {
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.tmp.%d", path, (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return -1;
    ssize_t len = strlen(line);
    if (write(fd, line, len) != len || write(fd, "\n", 1) != 1) {
        close(fd); unlink(tmp); return -1;
    }
    close(fd);
    if (rename(tmp, path) < 0) {
        unlink(tmp);
        return -1;
    }
    return 0;
}

long util_file_size(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fclose(f);
    return sz;
}

int util_rotate_log(const char *path, int keep) {
    char old[PATH_MAX], cur[PATH_MAX];
    for (int i = keep - 1; i >= 1; i--) {
        snprintf(old, sizeof old, "%s.%d", path, i);
        snprintf(cur, sizeof cur, "%s.%d", path, i + 1);
        rename(old, cur);
    }
    if (keep >= 1) {
        char one[PATH_MAX];
        snprintf(one, sizeof one, "%s.1", path);
        rename(path, one);
    } else {
        unlink(path);
    }
    return 0;
}

int util_parse_size(const char *s, size_t *out) {
    if (!s || !*s) return -1;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (end == s) return -1;
    if (*end == 'K' || *end == 'k') v *= 1024ULL;
    else if (*end == 'M' || *end == 'm') v *= 1024ULL * 1024;
    else if (*end == 'G' || *end == 'g') v *= 1024ULL * 1024 * 1024;
    *out = (size_t)v;
    return 0;
}
