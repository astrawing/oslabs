#define _GNU_SOURCE

#include "game.h"

#include <sys/random.h>
#include <stdlib.h>
#include <string.h>

int get_random_4(char result[SECRET_LEN + 1]) {
    while (1) {
        unsigned char buf[SECRET_LEN];
#ifdef __APPLE__
        arc4random_buf(buf, sizeof(buf));
#else
        if (getrandom(buf, sizeof(buf), 0) != (ssize_t)sizeof(buf))
            return -1;
#endif

        for (int i = 0; i < SECRET_LEN; i++)
            result[i] = '0' + (buf[i] % 10);

        int ok = 1;
        for (int i = 0; i < SECRET_LEN && ok; i++)
            for (int j = i + 1; j < SECRET_LEN; j++)
                if (result[i] == result[j]) { ok = 0; break; }

        if (ok) {
            result[SECRET_LEN] = '\0';
            return 0;
        }
    }
}

int is_letter_in(char l, const char str[SECRET_LEN + 1]) {
    for (const char *p = str; *p != '\0'; p++) {
        if (l == *p) return 1;
    }
    return 0;
}

void count_bc(const char target[SECRET_LEN + 1], const char guess[SECRET_LEN + 1],
              int *bulls, int *cows) {
    int b = 0, c = 0;
    for (int i = 0; i < SECRET_LEN; i++) {
        if (is_letter_in(guess[i], target)) {
            if (guess[i] == target[i]) b++;
            else c++;
        }
    }
    *bulls = b; *cows = c;
}

int is_guess_valid(const char *s) {
    if (strlen(s) != SECRET_LEN) return 0;
    for (int i = 0; i < SECRET_LEN; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        for (int j = i + 1; j < SECRET_LEN; j++)
            if (s[i] == s[j]) return 0;
    }
    return 1;
}
