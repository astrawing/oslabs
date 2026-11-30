#include "contract.h"
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>

#define PRINT(stream, message) {           \
    const char *msg = (message);           \
    if (msg) {                             \
        write((stream), msg, strlen(msg)); \
    }                                      \
} 

#define PRINT_FLOAT(stream, message, val) {                                          \
    char buf[256];                                                                   \
    int len = snprintf(buf, sizeof(buf), "%s%f\n", (message), (double)(val));          \
    if (len > 0) {                                                                   \
        size_t to_write = (size_t)len < sizeof(buf) ? (size_t)len : sizeof(buf) - 1; \
        write((stream), buf, to_write);                                              \
    }                                                                                \
}

typedef float (*cos_derivative_fn)(float, float);
typedef float (*pi_fn)(int);

int main() {
    char input[256];
    union arg {
        float a;
        long k;
    } arg1;
    float arg2;

    const char *paths[2] = {
        "./lib/libimpl1.so",
        "./lib/libimpl2.so"
    };

    void *handles[2] = { NULL, NULL };
    cos_derivative_fn cos_deriv[2] = { NULL, NULL };
    pi_fn pi_func[2] = { NULL, NULL };

    for (int i = 0; i < 2; i++) {
        handles[i] = dlopen(paths[i], RTLD_NOW | RTLD_LOCAL);
        if (handles[i] == NULL) {
            const char *e = dlerror();
            PRINT(STDERR_FILENO, "dlopen error: ");
            PRINT(STDERR_FILENO, e);
            PRINT(STDERR_FILENO, "\n");
            for (int j = 0; j < i; j++) dlclose(handles[j]);
            return 1;
        }

        dlerror();
        cos_deriv[i] = (cos_derivative_fn)dlsym(handles[i], "cos_derivative");
        const char *e1 = dlerror();
        pi_func[i] = (pi_fn)dlsym(handles[i], "pi");
        const char *e2 = dlerror();
        if (e1 || e2) {
            PRINT(STDERR_FILENO, "dlsym error: ");
            PRINT(STDERR_FILENO, e1);
            PRINT(STDERR_FILENO, e2);
            PRINT(STDERR_FILENO, "\n");
            for (int j = 0; j <= i; j++) dlclose(handles[j]);
            return 1;
        }
    }

    int current = 0; 

    PRINT(STDIN_FILENO, "  0            - switch implementation (#1 <-> #2)\n");
    PRINT(STDIN_FILENO, "  1 <a> <dx>   - cos_derivative(a, dx)\n");
    PRINT(STDIN_FILENO, "  2 <k>        - pi(k), k terms of the series\n");
    PRINT(STDIN_FILENO, "  <empty line> - quit\n");
    PRINT(STDIN_FILENO, "  Current impl - 1\n");
    while (fgets(input, sizeof(input), stdin) != NULL) {
        char *token = strtok(input, " ,;\n");
        int func = 0;
        if (token == NULL) break;
        if (strcmp(token, "0") == 0) {
            current = 1 - current;
            printf("Switched to implementation #%d\n", current + 1);
            continue;
        } else if (strcmp(token, "1") == 0) {
            func = 1;
        } else if (strcmp(token, "2") == 0) {
            func = 2;
        } else {
            PRINT(STDERR_FILENO, "Invalid function.\n");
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

            res = cos_deriv[current](arg1.a, arg2);
        } else {
            arg1.k = strtol(token, &p, 10);

            res = pi_func[current](arg1.k);
        }
        PRINT_FLOAT(STDIN_FILENO, "Result: ", res);
    }

    dlclose(handles[0]);
    dlclose(handles[1]);
    return 0;
}