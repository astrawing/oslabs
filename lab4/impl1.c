#include "contract.h"
#include <math.h>

float cos_derivative(float a, float dx) {
    return (cosf(a + dx) - cosf(a)) / dx;
}

float pi(int k) {
    double sum = 0.0;

    for (int i = 0; i < k; i++) {
        double term = 1.0 / (2 * i + 1);

        if (i % 2 == 0)
            sum += term;
        else
            sum -= term;
    }

    return (float)(4.0 * sum);
}