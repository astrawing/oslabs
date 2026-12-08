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

static void show_help(void) {
    printf(
        "Команды:\n"
        "  new <N>      - создать игру на N игроков\n"
        "  find         - найти игру\n"
        "  guess <XXXX> - назвать число (4 разные цифры), когда ваш ход\n"
        "  leave        - выйти из игры\n"
        "  quit         - выход из программы\n"
        "  help         - эта справка\n");
}

static void on_server_line(const char *line) {
    char head[8], a[64], b[64], c[64];

    if (sscanf(line, "%7s", head) != 1)
        return;

    if (!strcmp(head, "ERR")) {
        const char *msg = line + 4;               /* после "ERR " */
        printf("[ошибка] %s\n", msg);
        return;
    }
    if (!strcmp(head, "MSG")) {
        if (sscanf(line + 4, "%63s", a) != 1)
            return;

        if (!strcmp(a, "JOINED")) {                /* MSG JOINED nick k/n */
            if (sscanf(line + 4, "%*s %63s %63s", b, c) == 2)
                printf("* Игрок «%s» подключился, в игре %s *\n", b, c);
            return;
        }
        if (!strcmp(a, "START")) {                 /* MSG START nick1 nick2 ... */
            printf("=== Игра началась! Порядок ходов: %s ===\n", line + 9);
            return;
        }
        if (!strcmp(a, "TURN")) {                  /* MSG TURN nick */
            if (sscanf(line + 4, "%*s %63s", b) == 1)
                printf("-> Ход игрока «%s»\n", b);
            return;
        }
        if (!strcmp(a, "RESULT")) {                /* MSG RESULT nick guess b c */
            char nick[64], guess[64];
            int bulls = 0, cows = 0;
            if (sscanf(line + 4, "%*s %63s %63s %d %d",
                       nick, guess, &bulls, &cows) == 4)
                printf("  «%s» назвал %s: быки = %d, коровы = %d\n",
                       nick, guess, bulls, cows);
            return;
        }
        if (!strcmp(a, "WIN")) {                   /* MSG WIN nick */
            if (sscanf(line + 4, "%*s %63s", b) == 1)
                printf("=== «%s» угадал число! Победа! ===\n", b);
            return;
        }
        if (!strcmp(a, "LEFT")) {                  /* MSG LEFT nick */
            if (sscanf(line + 4, "%*s %63s", b) == 1)
                printf("* Игрок «%s» покинул игру *\n", b);
            return;
        }
        if (!strcmp(a, "END")) {                   /* MSG END ... */
            printf("=== Игра прервана ===\n");
            return;
        }
        return;
    }
    if (!strcmp(head, "OK")) {
        if (sscanf(line + 3, "%63s", a) != 1)      /* голое "OK" после GUESS */
            return;

        if (!strcmp(a, "HELLO"))                   return; /* баннер сервера */
        if (!strcmp(a, "NAME")) {                  /* OK NAME nick */
            if (sscanf(line + 3, "%*s %63s", b) == 1)
                printf("Вы вошли как «%s»\n", b);
            return;
        }
        if (!strcmp(a, "CREATED")) {               /* OK CREATED game-N */
            if (sscanf(line + 3, "%*s %63s", b) == 1)
                printf("Вы создали игру «%s» и ждёте остальных игроков...\n", b);
            return;
        }
        if (!strcmp(a, "JOINED")) {                /* OK JOINED game-N */
            if (sscanf(line + 3, "%*s %63s", b) == 1)
                printf("Вы вошли в игру «%s»\n", b);
            return;
        }
        if (!strcmp(a, "LEFT")) {
            printf("Вы вышли из игры\n");
            return;
        }
        if (!strcmp(a, "BYE")) {
            printf("Отключение от сервера...\n");
            return;
        }
        return;
    }
}

static void *reader_thread(void *arg) {
    (void)arg;
    line_reader lr;
    lr_init(&lr, sock);
    char line[LINE_CAP];
    int r;
    while ((r = recv_line(&lr, line, sizeof(line))) == 1)
        on_server_line(line);
    printf("Соединение с сервером потеряно.\n");
    return NULL;
}

static void trim(char *s) {
    s[strcspn(s, "\r\n")] = '\0';
    char *p = s;
    while (*p == ' ')
        p++;
    memmove(s, p, strlen(p) + 1);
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
        fprintf(stderr, "Не удалось разрешить адрес %s\n", argv[1]);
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

    /* ввод имени до всего остального */
    char name[64];
    printf("Подключено к серверу %s:%d\n", argv[1], port);
    printf("Ваше имя: ");
    fflush(stdout);
    if (!fgets(name, sizeof(name), stdin))
        return 1;
    trim(name);
    if (!name[0])
        snprintf(name, sizeof(name), "player");
    send_fmt(sock, "NAME %s\n", name);

    show_help();

    char line[LINE_CAP];
    for (;;) {
        printf("> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin))
            break;
        trim(line);
        if (!line[0])
            continue;

        char cmd[16], arg[64] = "";
        if (sscanf(line, "%15s %63s", cmd, arg) < 1)
            continue;

        if (!strcmp(cmd, "help")) {
            show_help();
        } else if (!strcmp(cmd, "quit") || !strcmp(cmd, "exit")) {
            send_fmt(sock, "QUIT\n");
            break;
        } else if (!strcmp(cmd, "new")) {
            int n = 0;
            if (sscanf(arg, "%d", &n) != 1 || n < 1 || n > MAX_PLAYERS)
                printf("Укажите число игроков от 1 до %d: new <N>\n", MAX_PLAYERS);
            else
                send_fmt(sock, "NEW %d\n", n);
        } else if (!strcmp(cmd, "find")) {
            send_fmt(sock, "FIND\n");
        } else if (!strcmp(cmd, "guess")) {
            if (!arg[0])
                printf("Укажите число из 4 разных цифр: guess <XXXX>\n");
            else
                send_fmt(sock, "GUESS %s\n", arg);
        } else if (strlen(line) == 4 && !strcmp(cmd, line)) {
            /* короткая форма: просто ввести 4-значное число */
            send_fmt(sock, "GUESS %s\n", line);
        } else if (!strcmp(cmd, "leave")) {
            send_fmt(sock, "LEAVE\n");
        } else {
            printf("Неизвестная команда. Введите help для справки.\n");
        }
    }

    shutdown(sock, SHUT_RDWR);
    pthread_join(tid, NULL);
    close(sock);
    return 0;
}
