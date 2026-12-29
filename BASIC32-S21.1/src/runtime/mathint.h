#ifndef BASIC32_MATHINT_H
#define BASIC32_MATHINT_H

/* BASIC-32 integer-only intrinsic math operations. ANSI C89. */

typedef enum {
    B32_MATH_OK = 0,
    B32_MATH_INVALID_ARGUMENT,
    B32_MATH_OVERFLOW
} B32_MATH_STATUS;

B32_MATH_STATUS b32_math_abs(long value, long *result);
B32_MATH_STATUS b32_math_sgn(long value, long *result);
B32_MATH_STATUS b32_math_min(long left, long right, long *result);
B32_MATH_STATUS b32_math_max(long left, long right, long *result);
B32_MATH_STATUS b32_math_sqr(long value, long *result);
B32_MATH_STATUS b32_math_rnd(unsigned long *state, int has_limit,
                             long limit, long *result);
B32_MATH_STATUS b32_math_gcd(long left, long right, long *result);
B32_MATH_STATUS b32_math_lcm(long left, long right, long *result);
B32_MATH_STATUS b32_math_clamp(long value, long lower, long upper,
                               long *result);
B32_MATH_STATUS b32_math_is_odd(long value, long *result);
B32_MATH_STATUS b32_math_is_even(long value, long *result);

#endif
