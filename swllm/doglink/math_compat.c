#include <stdint.h>

typedef union {
    double value;
    uint64_t bits;
} DoubleBits;

static const double ln2 = 0.6931471805599453094;

static double exp_approx(double x) {
    if (x != x) return x;
    if (x > 89.0) return __builtin_huge_val();
    if (x < -105.0) return 0.0;
    const int n = (int)(x / ln2 + (x >= 0.0 ? 0.5 : -0.5));
    const double r = x - n * ln2;
    const double p = 1.0 + r * (1.0 + r * (1.0/2 + r * (1.0/6 + r * (1.0/24 +
                     r * (1.0/120 + r * (1.0/720 + r * (1.0/5040 + r/40320)))))));
    const DoubleBits scale = {.bits = (uint64_t)(n + 1023) << 52};
    return p * scale.value;
}

static double log_approx(double x) {
    DoubleBits value = {.value = x};
    if (x < 0.0) return __builtin_nan("");
    if (x == 0.0) return -__builtin_huge_val();
    if ((value.bits >> 52) == 0x7ff || x != x) return x;
    int exponent = (int)(value.bits >> 52) - 1023;
    value.bits = (value.bits & UINT64_C(0x000fffffffffffff)) | UINT64_C(0x3ff0000000000000);
    double m = value.value;
    if (m > 1.4142135623730951) {
        m *= 0.5;
        ++exponent;
    }
    const double y = (m - 1.0) / (m + 1.0);
    const double y2 = y * y;
    return exponent * ln2 + 2.0 * y * (1.0 + y2 * (1.0/3 + y2 * (1.0/5 +
           y2 * (1.0/7 + y2 * (1.0/9 + y2 * (1.0/11 + y2/13))))));
}

float expf(float x) { return (float)exp_approx(x); }

float log1pf(float x) {
    if (x > -0.0001f && x < 0.0001f) return x - 0.5f * x * x;
    return (float)log_approx(1.0 + (double)x);
}

float powf(float x, float y) {
    if (y == 0.0f) return 1.0f;
    return (float)exp_approx(y * log_approx(x));
}

double sqrt(double x) {
    double result;
    __asm__("sqrtsd %1, %0" : "=x"(result) : "x"(x));
    return result;
}

float sqrtf(float x) {
    float result;
    __asm__("sqrtss %1, %0" : "=x"(result) : "x"(x));
    return result;
}

void sincosf(float x, float* s, float* c) {
    // RoPE angles are token positions scaled by frequencies, not unrestricted floats.
    const double half_pi = 1.5707963267948966192;
    if (!(x > -0x1p52 && x < 0x1p52)) {
        *s = *c = __builtin_nanf("");
        return;
    }
    const long long q = (long long)(x / half_pi + (x >= 0 ? 0.5 : -0.5));
    const double r = x - q * half_pi;
    const double r2 = r * r;
    const float a = (float)(r * (1.0 + r2 * (-1.0/6 + r2 * (1.0/120 +
                    r2 * (-1.0/5040 + r2 * (1.0/362880 - r2/39916800))))));
    const float b = (float)(1.0 + r2 * (-1.0/2 + r2 * (1.0/24 + r2 * (-1.0/720 +
                    r2 * (1.0/40320 + r2 * (-1.0/3628800 + r2/479001600))))));
    switch ((unsigned)q & 3u) {
        case 0: *s = a; *c = b; break;
        case 1: *s = b; *c = -a; break;
        case 2: *s = -a; *c = -b; break;
        default: *s = -b; *c = a; break;
    }
}

float sinf(float x) { float s, c; sincosf(x, &s, &c); return s; }
float cosf(float x) { float s, c; sincosf(x, &s, &c); return c; }
