#include "contract.h"
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#define PRINT(stream, message) {      \
    const char msg[] = message;       \
    write(stream, msg, sizeof(msg));  \
}

#define PRINT_FLOAT(stream, message, val) {                                          \
    char buf[256];                                                                   \
    int len = snprintf(buf, sizeof(buf), "%s%f\n", (message), (double)(val));          \
    if (len > 0) {                                                                   \
        size_t to_write = (size_t)len < sizeof(buf) ? (size_t)len : sizeof(buf) - 1; \
        write((stream), buf, to_write);                                              \
    }                                                                                \
}

int main() {
    char input[256];
    union arg {
        float a;
        long k;
    } arg1;
    float arg2;

    PRINT(STDIN_FILENO, "  1 <a> <dx>   - cos_derivative(a, dx)\n");
    PRINT(STDIN_FILENO, "  2 <k>        - pi(k), k terms of the series\n");
    PRINT(STDIN_FILENO, "  <empty line> - quit\n");
    while (fgets(input, sizeof(input), stdin) != NULL) {
        char *token = strtok(input, " ,;\n");
        if (token == NULL) break;    
        int func = 0;
        if (strcmp(token, "\n") == 0) break;
        if (strcmp(token, "1") == 0 ) {
            func = 1;
        } else if (strcmp(token , "2") == 0 ) {
            func = 2;
        } else {
            PRINT(STDERR_FILENO, "Invalid function.\n")
            continue;
        }

        token = strtok(NULL, " ,;\n");
        if (token == NULL) {
            PRINT(STDERR_FILENO, "Missing arguments.\n");
            continue;
        }
        char *p;
        float res = 0.0;
        if (func == 1) {
            arg1.a = strtof(token, &p);

            token = strtok(NULL, " ,;\n");
            if (token == NULL) {
                PRINT(STDERR_FILENO, "Missing arguments.\n");
                continue;
            }
            
            arg2 = strtof(token, &p);

            res = cos_derivative(arg1.a, arg2);
        } else {
            arg1.k = strtol(token, &p, 10);

            res = pi(arg1.k);
        }

        PRINT_FLOAT(STDIN_FILENO, "Result: ", res);
    }
}