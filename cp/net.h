#ifndef NET_H
#define NET_H

#include <stddef.h>

int send_all(int fd, const void *buf, size_t len);
int send_fmt(int fd, const char *fmt, ...);

typedef struct {
    int    fd;
    char   buf[1024];
    size_t len;
} line_reader;

void lr_init(line_reader *lr, int fd);
int  recv_line(line_reader *lr, char *out, size_t cap);

#endif
