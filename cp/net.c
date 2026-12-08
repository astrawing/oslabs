#define _GNU_SOURCE

#include "net.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

int send_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    while (len > 0) {
#ifdef MSG_NOSIGNAL
        ssize_t n = send(fd, p, len, MSG_NOSIGNAL);
#else
        ssize_t n = send(fd, p, len, 0);
#endif
        if (n > 0) {
            p += n;
            len -= (size_t)n;
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        return -1;
    }
    return 0;
}

int send_fmt(int fd, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0)
        return -1;
    if ((size_t)n >= sizeof(buf))
        n = (int)sizeof(buf) - 1;
    return send_all(fd, buf, (size_t)n);
}

void lr_init(line_reader *lr, int fd) {
    lr->fd = fd;
    lr->len = 0;
}

int recv_line(line_reader *lr, char *out, size_t cap) {
    for (;;) {
        char *nl = memchr(lr->buf, '\n', lr->len);
        if (nl) {
            size_t line_len = (size_t)(nl - lr->buf);
            size_t total = line_len + 1;
            size_t n = line_len < cap - 1 ? line_len : cap - 1;
            memcpy(out, lr->buf, n);
            out[n] = '\0';
            if (n > 0 && out[n - 1] == '\r')
                out[n - 1] = '\0';
            memmove(lr->buf, nl + 1, lr->len - total);
            lr->len -= total;
            return 1;
        }
        if (lr->len == sizeof(lr->buf)) {
            lr->len = 0;
            return -1;
        }
        ssize_t r = recv(lr->fd, lr->buf + lr->len, sizeof(lr->buf) - lr->len, 0);
        if (r > 0) {
            lr->len += (size_t)r;
            continue;
        }
        if (r == 0)
            return 0;
        if (errno == EINTR)
            continue;
        return -1;
    }
}
