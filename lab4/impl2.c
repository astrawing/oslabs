#include "contract.h"
#include <math.h>

float cos_derivative(float a, float dx) {
    return (cosf(a + dx) - cosf(a - dx)) / (2 * dx);
}

float pi(int k) {
    double product = 1.0;

    for (int i = 1; i <= k; i++) {
        product *= (4.0 * i * i) / (4.0 * i * i - 1);
    }

    return (float)(2.0 * product);
}