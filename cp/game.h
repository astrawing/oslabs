#ifndef GAME_H
#define GAME_H

#define SECRET_LEN 4

int  get_random_4(char result[SECRET_LEN + 1]);
int  is_letter_in(char l, const char str[SECRET_LEN + 1]);
void count_bc(const char target[SECRET_LEN + 1], const char guess[SECRET_LEN + 1],
              int *bulls, int *cows);
int  is_guess_valid(const char *s);

#endif
