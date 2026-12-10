// Big numbers as base-10 logarithms: the game runs past 1e308 (double range) without a bignum library.
// A Num holds log10(value); zero is NUM_ZERO (-inf). Products are sums, powers are products.
#pragma once
#include <math.h>
#include <stddef.h>

typedef double Num;
#define NUM_ZERO (-INFINITY)
#define NUM_ONE 0.0
#define NUM_INF_LOG 308.25471555991675 // log10(2^1024): the "white point" (Infinity)

static inline Num n_of(double v) { return v > 0 ? log10(v) : NUM_ZERO; }
static inline double n_val(Num a) { return a < 308 ? pow(10.0, a) : INFINITY; }
static inline int n_zero(Num a) { return isinf(a) && a < 0; }
Num n_add(Num a, Num b);
Num n_sub(Num a, Num b); // a - b, clamps at zero
Num n_floor(Num a);      // floor(value) for small values, unchanged above 1e15
// "123.456", "12,3", "1,23e45", "e1,23e6"
void n_suffix(char *b, size_t n, double k);
void n_fmt(char *b, size_t n, Num a);
void n_fmt_int(char *b, size_t n, Num a); // no decimals below 1e6

// guard for the big late-game formulas (0.5.2): NaN counts as nothing, anything beyond e(1e12) is cut
// (the game ends near e(3e9) Licht, so the cap only catches an overflow, never a real value)
#define NUM_CAP 1e12
static inline Num num_cap(Num x) { return x != x ? NUM_ZERO : x > NUM_CAP ? NUM_CAP : x; }
