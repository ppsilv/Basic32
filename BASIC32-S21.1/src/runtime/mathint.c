#include "mathint.h"

#define B32_MATH_I32_MIN (-2147483647L - 1L)
#define B32_MATH_I32_MAX 2147483647L

B32_MATH_STATUS b32_math_abs(long value, long *result)
{
    if (result == (long *)0 || value < B32_MATH_I32_MIN ||
        value > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    if (value == B32_MATH_I32_MIN) {
        return B32_MATH_OVERFLOW;
    }
    *result = (value < 0L) ? -value : value;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_sgn(long value, long *result)
{
    if (result == (long *)0 || value < B32_MATH_I32_MIN ||
        value > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    *result = (value < 0L) ? -1L : ((value > 0L) ? 1L : 0L);
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_min(long left, long right, long *result)
{
    if (result == (long *)0 || left < B32_MATH_I32_MIN ||
        left > B32_MATH_I32_MAX || right < B32_MATH_I32_MIN ||
        right > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    *result = (left < right) ? left : right;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_max(long left, long right, long *result)
{
    if (result == (long *)0 || left < B32_MATH_I32_MIN ||
        left > B32_MATH_I32_MAX || right < B32_MATH_I32_MIN ||
        right > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    *result = (left > right) ? left : right;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_sqr(long value, long *result)
{
    unsigned long low;
    unsigned long high;
    unsigned long middle;
    unsigned long number;

    if (result == (long *)0 || value < 0L || value > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    number = (unsigned long)value;
    low = 0UL;
    high = 46340UL;
    while (low <= high) {
        middle = low + (high - low) / 2UL;
        if (middle == 0UL || middle <= number / middle) {
            low = middle + 1UL;
        } else {
            high = middle - 1UL;
        }
    }
    *result = (long)high;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_rnd(unsigned long *state, int has_limit,
                             long limit, long *result)
{
    if (state == (unsigned long *)0 || result == (long *)0 ||
        (has_limit && (limit <= 0L || limit > B32_MATH_I32_MAX))) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    /* LCG modulo 2^31. Masking gives identical results on 32/64-bit hosts. */
    *state = (*state * 1103515245UL + 12345UL) & 0x7fffffffUL;
    if (has_limit) {
        *result = (long)(*state % (unsigned long)limit);
    } else {
        *result = (long)*state;
    }
    return B32_MATH_OK;
}


static unsigned long math_magnitude(long value)
{
    if (value < 0L) {
        return (unsigned long)(-(value + 1L)) + 1UL;
    }
    return (unsigned long)value;
}

static unsigned long math_gcd_unsigned(unsigned long left,
                                        unsigned long right)
{
    unsigned long remainder;

    while (right != 0UL) {
        remainder = left % right;
        left = right;
        right = remainder;
    }
    return left;
}

B32_MATH_STATUS b32_math_gcd(long left, long right, long *result)
{
    unsigned long value;

    if (result == (long *)0 || left < B32_MATH_I32_MIN ||
        left > B32_MATH_I32_MAX || right < B32_MATH_I32_MIN ||
        right > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    value = math_gcd_unsigned(math_magnitude(left), math_magnitude(right));
    if (value > (unsigned long)B32_MATH_I32_MAX) {
        return B32_MATH_OVERFLOW;
    }
    *result = (long)value;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_lcm(long left, long right, long *result)
{
    unsigned long a;
    unsigned long b;
    unsigned long divisor;
    unsigned long reduced;

    if (result == (long *)0 || left < B32_MATH_I32_MIN ||
        left > B32_MATH_I32_MAX || right < B32_MATH_I32_MIN ||
        right > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    a = math_magnitude(left);
    b = math_magnitude(right);
    if (a == 0UL || b == 0UL) {
        *result = 0L;
        return B32_MATH_OK;
    }
    divisor = math_gcd_unsigned(a, b);
    reduced = a / divisor;
    if (reduced > (unsigned long)B32_MATH_I32_MAX / b) {
        return B32_MATH_OVERFLOW;
    }
    *result = (long)(reduced * b);
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_clamp(long value, long lower, long upper,
                               long *result)
{
    if (result == (long *)0 || value < B32_MATH_I32_MIN ||
        value > B32_MATH_I32_MAX || lower < B32_MATH_I32_MIN ||
        lower > B32_MATH_I32_MAX || upper < B32_MATH_I32_MIN ||
        upper > B32_MATH_I32_MAX || lower > upper) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    if (value < lower) {
        *result = lower;
    } else if (value > upper) {
        *result = upper;
    } else {
        *result = value;
    }
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_is_odd(long value, long *result)
{
    if (result == (long *)0 || value < B32_MATH_I32_MIN ||
        value > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    *result = (value % 2L != 0L) ? -1L : 0L;
    return B32_MATH_OK;
}

B32_MATH_STATUS b32_math_is_even(long value, long *result)
{
    if (result == (long *)0 || value < B32_MATH_I32_MIN ||
        value > B32_MATH_I32_MAX) {
        return B32_MATH_INVALID_ARGUMENT;
    }
    *result = (value % 2L == 0L) ? -1L : 0L;
    return B32_MATH_OK;
}
