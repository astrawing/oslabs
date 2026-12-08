#define _GNU_SOURCE

#include "net.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int sock;

static void *reader_thread(void *arg) {
    (void)arg;
    line_reader lr;
    lr_init(&lr, sock);
    char line[LINE_CAP];
    int r;
    while ((r = recv_line(&lr, line, sizeof(line))) == 1)
        printf("<< %s\n", line);
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s <host> [port]\n", argv[0]);
        return 1;
    }
    int port = argc > 2 ? atoi(argv[2]) : DEFAULT_PORT;

    signal(SIGPIPE, SIG_IGN);

    char portstr[16];
    snprintf(portstr, sizeof(portstr), "%d", port);

    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;          /* TCP IPv4 */
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(argv[1], portstr, &hints, &res) != 0) {
        fprintf(stderr, "cannot resolve %s\n", argv[1]);
        return 1;
    }

    sock = socket(res->ai_family, res->ai_socktype, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }
    if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        perror("connect");
        return 1;
    }
    freeaddrinfo(res);

    pthread_t tid;
    pthread_create(&tid, NULL, reader_thread, NULL);

    printf("commands: NAME <nick>, NEW <n>, FIND, GUESS <1234>, LEAVE, QUIT\n");
    char line[LINE_CAP];
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0])
            continue;
        if (send_fmt(sock, "%s\n", line) < 0)
            break;
    }

    shutdown(sock, SHUT_RDWR);
    pthread_join(tid, NULL);
    close(sock);
    return 0;
}
