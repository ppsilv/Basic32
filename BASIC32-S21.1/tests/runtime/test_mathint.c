#include <stdio.h>

#include "mathint.h"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void test_abs_sgn(void)
{
    long result;

    tests_run++;
    if (b32_math_abs(-12L, &result) != B32_MATH_OK || result != 12L) {
        fail_test("ABS", "negative value was not made positive");
    }
    if (b32_math_abs((-2147483647L - 1L), &result) != B32_MATH_OVERFLOW) {
        fail_test("ABS minimum", "minimum integer overflow was not detected");
    }
    if (b32_math_sgn(-5L, &result) != B32_MATH_OK || result != -1L ||
        b32_math_sgn(0L, &result) != B32_MATH_OK || result != 0L ||
        b32_math_sgn(8L, &result) != B32_MATH_OK || result != 1L) {
        fail_test("SGN", "sign result was incorrect");
    }
}

static void test_min_max(void)
{
    long result;

    tests_run++;
    if (b32_math_min(2L, 8L, &result) != B32_MATH_OK || result != 2L ||
        b32_math_max(2L, 8L, &result) != B32_MATH_OK || result != 8L) {
        fail_test("MIN/MAX", "minimum or maximum was incorrect");
    }
}

static void test_integer_sqr(void)
{
    long result;

    tests_run++;
    if (b32_math_sqr(80L, &result) != B32_MATH_OK || result != 8L ||
        b32_math_sqr(81L, &result) != B32_MATH_OK || result != 9L ||
        b32_math_sqr(0L, &result) != B32_MATH_OK || result != 0L) {
        fail_test("SQR", "integer square root was incorrect");
    }
    if (b32_math_sqr(-1L, &result) != B32_MATH_INVALID_ARGUMENT) {
        fail_test("SQR negative", "negative input was accepted");
    }
}

static void test_rnd(void)
{
    unsigned long state;
    long result;

    tests_run++;
    state = 1UL;
    if (b32_math_rnd(&state, 1, 10L, &result) != B32_MATH_OK ||
        result < 0L || result >= 10L) {
        fail_test("RND limit", "bounded random number was outside range");
    }
    if (b32_math_rnd(&state, 0, 0L, &result) != B32_MATH_OK ||
        result < 0L || result > 2147483647L) {
        fail_test("RND", "unbounded random integer was outside range");
    }
    if (b32_math_rnd(&state, 1, 0L, &result) != B32_MATH_INVALID_ARGUMENT) {
        fail_test("RND zero limit", "zero limit was accepted");
    }
    if (b32_math_rnd(&state, 1, -5L, &result) != B32_MATH_INVALID_ARGUMENT) {
        fail_test("RND negative limit", "negative limit was accepted");
    }
}


static void test_gcd_lcm(void)
{
    long result;

    tests_run++;
    if (b32_math_gcd(48L, 18L, &result) != B32_MATH_OK || result != 6L ||
        b32_math_gcd(-24L, 18L, &result) != B32_MATH_OK || result != 6L) {
        fail_test("GCD", "greatest common divisor was incorrect");
    }
    if (b32_math_lcm(12L, 18L, &result) != B32_MATH_OK || result != 36L ||
        b32_math_lcm(0L, 18L, &result) != B32_MATH_OK || result != 0L) {
        fail_test("LCM", "least common multiple was incorrect");
    }
    if (b32_math_gcd((-2147483647L - 1L), 0L, &result) !=
        B32_MATH_OVERFLOW) {
        fail_test("GCD overflow", "unrepresentable gcd was accepted");
    }
    if (b32_math_lcm(2147483647L, 2L, &result) != B32_MATH_OVERFLOW) {
        fail_test("LCM overflow", "unrepresentable lcm was accepted");
    }
}

static void test_clamp(void)
{
    long result;

    tests_run++;
    if (b32_math_clamp(15L, 1L, 10L, &result) != B32_MATH_OK ||
        result != 10L ||
        b32_math_clamp(-5L, 1L, 10L, &result) != B32_MATH_OK ||
        result != 1L ||
        b32_math_clamp(5L, 1L, 10L, &result) != B32_MATH_OK ||
        result != 5L) {
        fail_test("CLAMP", "clamping result was incorrect");
    }
    if (b32_math_clamp(5L, 10L, 1L, &result) !=
        B32_MATH_INVALID_ARGUMENT) {
        fail_test("CLAMP bounds", "reversed bounds were accepted");
    }
}

static void test_parity(void)
{
    long result;

    tests_run++;
    if (b32_math_is_odd(-3L, &result) != B32_MATH_OK || result != -1L ||
        b32_math_is_odd(4L, &result) != B32_MATH_OK || result != 0L ||
        b32_math_is_even(0L, &result) != B32_MATH_OK || result != -1L ||
        b32_math_is_even(7L, &result) != B32_MATH_OK || result != 0L) {
        fail_test("ISODD/ISEVEN", "parity result was incorrect");
    }
}

int main(void)
{
    test_abs_sgn();
    test_min_max();
    test_integer_sqr();
    test_rnd();
    test_gcd_lcm();
    test_clamp();
    test_parity();
    if (failures != 0UL) {
        printf("FAIL: %lu of %lu integer math test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu integer math test groups completed.\n", tests_run);
    return 0;
}
