#include <sys/random.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

#define SECRET_LEN   4
#define MAX_NAME     32
#define MAX_PLAYERS  2
#define IN_CAP       1024      
#define OUT_CAP      8192

typedef enum { S_NEW, S_LOBBY, S_WAITING, S_PLAYING } sess_state;
typedef enum { G_WAITING, G_RUNNING } game_state;

typedef struct {
    char         name[MAX_NAME];
    game_state   state;
    int          capacity;           /* заявленное число игроков */
    int          count;              /* сейчас в игре */
    session     *players[MAX_PLAYERS];
    char         secret[SECRET_LEN + 1];
    int          turn;               /* индекс игрока, чей ход */
    struct game *next;               /* односвязный список в порядке создания */
} game;

typedef struct {
    int          fd;                 /* -1 = слот свободен */
    sess_state   state;
    char         name[MAX_NAME];
    char         in[IN_CAP];   size_t in_len;
    char         out[OUT_CAP]; size_t out_len;
    struct game *game;
    int          closing;            /* закрыть после отправки out */
} session;

int get_random_4(char result[5]) {
    while (1) {
        unsigned char buf[4];
        if (getrandom(buf, sizeof(buf), 0) != (ssize_t)sizeof(buf))
            return -1;

        for (int i = 0; i < 4; i++)
            result[i] = '0' + (buf[i] % 10);

        int ok = 1;
        for (int i = 0; i < 4 && ok; i++)
            for (int j = i + 1; j < 4; j++)
                if (result[i] == result[j]) { ok = 0; break; }

        if (ok) {
            result[4] = '\0';
            return 0;
        }
    }
}

int is_letter_in(char l, const char str[5]) {
    for (const char *p = str; *p != '\0'; p++) {
        if (l == *p) return 1;
    }
    return 0;
}

void count_bc(const char target[5], const char guess[5], int *bulls, int *cows) {
    int b = 0, c = 0;
    for (int i = 0; i < 4; i++) {
        if (is_letter_in(guess[i], target)) {
            if (guess[i] == target[i]) b++;
            else c++;
        }
    }
    *bulls = b; *cows = c;
}

int  is_guess_valid(const char *s) {
    if (strlen(s) != 4) return 0;
    int ok = 1;
    for (int i = 0; i < 4; i++)
        for (int j = i + 1; j < 4; j++)
            if (s[i] != s[j]) return 0;
    return 1;
}

int main(int argc, char const *argv[]) {
    char target[5];
    get_random_4(target);
    for (int i = 0; i < 20; ++i) {
        char buf[5];
        get_random_4(buf);
        int b, c;
        count_bc(target, buf, &b, &c);
        printf("right_answer = %s\tguess = %s\tbulls = %d\tcows = %d\n", target, buf, b, c);
    }
    return 0;
}

