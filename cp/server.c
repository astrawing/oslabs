#define _GNU_SOURCE

#include "game.h"
#include "net.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

typedef enum { S_NEW, S_LOBBY, S_PLAYING } sess_state;
typedef enum { G_WAITING, G_RUNNING, G_FINISHED } game_state;

typedef struct game game;
typedef struct session session;

struct session {
    int        fd;
    sess_state state;
    char       name[MAX_NAME];
    game      *game;
};

struct game {
    char           name[MAX_NAME];
    game_state     state;
    int            capacity;
    int            count;
    session       *players[MAX_PLAYERS];
    char           secret[SECRET_LEN + 1];
    int            turn;
    game          *next;
    pthread_mutex_t lock;
    pthread_cond_t  turn_cv;
};

static game *games;
static pthread_mutex_t games_lock = PTHREAD_MUTEX_INITIALIZER;
static int next_game_id = 1;

/* ---- рассылка: вызывается под g->lock ---- */

static void broadcast(game *g, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if ((size_t)n >= sizeof(buf))
        n = (int)sizeof(buf) - 1;

    for (int i = 0; i < g->count; i++) {
        if (g->players[i])
            send_fmt(g->players[i]->fd, "%s\n", buf);
    }
}

/* ---- игровые переходы: вызываются под g->lock (и games_lock при создании) ---- */

static void start_game_locked(game *g) {
    if (get_random_4(g->secret) != 0)
        return;

    char order[512] = "MSG START";
    for (int i = 0; i < g->count; i++) {
        g->players[i]->state = S_PLAYING;
        strncat(order, " ", sizeof(order) - strlen(order) - 1);
        strncat(order, g->players[i]->name, sizeof(order) - strlen(order) - 1);
    }
    g->state = G_RUNNING;
    g->turn = 0;

    broadcast(g, "%s", order);
    broadcast(g, "MSG TURN %s", g->players[g->turn]->name);
    pthread_cond_broadcast(&g->turn_cv);
}

static void add_player_locked(game *g, session *s) {
    g->players[g->count++] = s;
    s->game = g;
    s->state = S_LOBBY;
    broadcast(g, "MSG JOINED %s %d/%d", s->name, g->count, g->capacity);
    if (g->count == g->capacity)
        start_game_locked(g);
}

static void remove_player_locked(game *g, session *s) {
    for (int i = 0; i < g->count; i++) {
        if (g->players[i] == s) {
            for (int j = i + 1; j < g->count; j++)
                g->players[j - 1] = g->players[j];
            g->count--;
            break;
        }
    }
    s->game = NULL;
    s->state = S_NEW;

    if (g->count > 0) {
        broadcast(g, "MSG LEFT %s", s->name);
        if (g->state == G_RUNNING) {
            g->state = G_FINISHED;
            broadcast(g, "MSG END game aborted");
            pthread_cond_broadcast(&g->turn_cv);
        }
    }
}

/* освобождение игры, в которой не осталось игроков; g->lock НЕ удерживается */
static void destroy_game(game *g) {
    pthread_mutex_destroy(&g->lock);
    pthread_cond_destroy(&g->turn_cv);
    free(g);
}

static void remove_game_from_list(game *g) {
    game **pp = &games;
    while (*pp && *pp != g)
        pp = &(*pp)->next;
    if (*pp)
        *pp = g->next;
    destroy_game(g);
}

/* ---- команды ---- */

static void cmd_new(session *s, int capacity) {
    if (!*s->name) {
        send_fmt(s->fd, "ERR set name first (NAME <nick>)\n");
        return;
    }
    if (s->game) {
        send_fmt(s->fd, "ERR already in game\n");
        return;
    }
    if (capacity < 1 || capacity > MAX_PLAYERS) {
        send_fmt(s->fd, "ERR capacity must be 1..%d\n", MAX_PLAYERS);
        return;
    }

    pthread_mutex_lock(&games_lock);

    game *g = calloc(1, sizeof(game));
    if (!g) {
        pthread_mutex_unlock(&games_lock);
        send_fmt(s->fd, "ERR oom\n");
        return;
    }
    snprintf(g->name, sizeof(g->name), "game-%d", next_game_id++);
    g->capacity = capacity;
    pthread_mutex_init(&g->lock, NULL);
    pthread_cond_init(&g->turn_cv, NULL);
    g->next = games;
    games = g;

    pthread_mutex_lock(&g->lock);
    add_player_locked(g, s);
    pthread_mutex_unlock(&g->lock);

    pthread_mutex_unlock(&games_lock);
    send_fmt(s->fd, "OK CREATED %s\n", g->name);
}

static void cmd_find(session *s) {
    if (!*s->name) {
        send_fmt(s->fd, "ERR set name first (NAME <nick>)\n");
        return;
    }
    if (s->game) {
        send_fmt(s->fd, "ERR already in game\n");
        return;
    }

    pthread_mutex_lock(&games_lock);
    for (game *g = games; g; g = g->next) {
        pthread_mutex_lock(&g->lock);
        if (g->state == G_WAITING && g->count < g->capacity) {
            add_player_locked(g, s);
            pthread_mutex_unlock(&g->lock);
            pthread_mutex_unlock(&games_lock);
            send_fmt(s->fd, "OK JOINED %s\n", g->name);
            return;
        }
        pthread_mutex_unlock(&g->lock);
    }
    pthread_mutex_unlock(&games_lock);
    send_fmt(s->fd, "ERR NO_GAME no waiting game, use NEW <n>\n");
}

static void cmd_guess(session *s, const char *guess) {
    game *g = s->game;
    if (!g) {
        send_fmt(s->fd, "ERR not in game\n");
        return;
    }
    if (!is_guess_valid(guess)) {
        send_fmt(s->fd, "ERR guess must be 4 distinct digits\n");
        return;
    }

    pthread_mutex_lock(&g->lock);

    if (g->state != G_RUNNING) {
        pthread_mutex_unlock(&g->lock);
        send_fmt(s->fd, "ERR game is not running\n");
        return;
    }

    while (g->state == G_RUNNING && g->players[g->turn] != s)
        pthread_cond_wait(&g->turn_cv, &g->lock);

    if (g->state != G_RUNNING) {
        pthread_mutex_unlock(&g->lock);
        send_fmt(s->fd, "ERR game is not running\n");
        return;
    }

    int bulls, cows;
    count_bc(g->secret, guess, &bulls, &cows);
    broadcast(g, "MSG RESULT %s %s %d %d", s->name, guess, bulls, cows);

    if (bulls == SECRET_LEN) {
        g->state = G_FINISHED;
        broadcast(g, "MSG WIN %s", s->name);
        pthread_cond_broadcast(&g->turn_cv);
    } else {
        g->turn = (g->turn + 1) % g->count;
        broadcast(g, "MSG TURN %s", g->players[g->turn]->name);
        pthread_cond_broadcast(&g->turn_cv);
    }

    pthread_mutex_unlock(&g->lock);
    send_fmt(s->fd, "OK\n");
}

static void cmd_leave(session *s) {
    game *g = s->game;
    if (!g) {
        send_fmt(s->fd, "ERR not in game\n");
        return;
    }

    pthread_mutex_lock(&games_lock);
    pthread_mutex_lock(&g->lock);

    remove_player_locked(g, s);

    if (g->count == 0) {
        remove_game_from_list(g);
        pthread_mutex_unlock(&games_lock);
    } else {
        pthread_mutex_unlock(&g->lock);
        pthread_mutex_unlock(&games_lock);
    }
    send_fmt(s->fd, "OK LEFT\n");
}

/* ---- поток на клиента ---- */

static void *client_thread(void *arg) {
    session *s = arg;
    line_reader lr;
    lr_init(&lr, s->fd);

    send_fmt(s->fd, "OK HELLO commands: NAME <nick>, NEW <n>, FIND, GUESS <1234>, LEAVE, QUIT\n");

    char line[LINE_CAP];
    int r;
    while ((r = recv_line(&lr, line, sizeof(line))) == 1) {
        char cmd[16], arg[64] = "";
        if (sscanf(line, "%15s %63s", cmd, arg) < 1)
            continue;

        if (!strcmp(cmd, "NAME")) {
            if (s->game) {
                send_fmt(s->fd, "ERR in game\n");
            } else if (!arg[0]) {
                send_fmt(s->fd, "ERR usage: NAME <nick>\n");
            } else {
                snprintf(s->name, sizeof(s->name), "%s", arg);
                send_fmt(s->fd, "OK NAME %s\n", s->name);
            }
        } else if (!strcmp(cmd, "NEW")) {
            int n = 0;
            if (sscanf(arg, "%d", &n) != 1)
                n = 0;
            cmd_new(s, n);
        } else if (!strcmp(cmd, "FIND")) {
            cmd_find(s);
        } else if (!strcmp(cmd, "GUESS")) {
            cmd_guess(s, arg);
        } else if (!strcmp(cmd, "LEAVE")) {
            cmd_leave(s);
        } else if (!strcmp(cmd, "QUIT")) {
            send_fmt(s->fd, "OK BYE\n");
            break;
        } else {
            send_fmt(s->fd, "ERR unknown command\n");
        }
    }

    cmd_leave(s);   /* разрыв соединения == выход из игры */
    close(s->fd);
    free(s);
    return NULL;
}

int main(int argc, char **argv) {
    int port = argc > 1 ? atoi(argv[1]) : DEFAULT_PORT;

    signal(SIGPIPE, SIG_IGN);

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        perror("socket");
        return 1;
    }
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);

    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        return 1;
    }
    if (listen(lfd, 16) < 0) {
        perror("listen");
        return 1;
    }
    printf("server on port %d\n", port);

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR)
                continue;
            perror("accept");
            continue;
        }

        session *s = calloc(1, sizeof(session));
        if (!s) {
            close(cfd);
            continue;
        }
        s->fd = cfd;
        s->state = S_NEW;

        pthread_t tid;
        if (pthread_create(&tid, &attr, client_thread, s) != 0) {
            close(cfd);
            free(s);
        }
    }
}
