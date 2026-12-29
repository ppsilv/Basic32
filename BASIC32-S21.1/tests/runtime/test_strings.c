#include <stdio.h>
#include <string.h>

#include "strings.h"
#include "memory.h"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int expect_text(const char *name, B32_STRING_STATUS status,
                       char *text, unsigned long length,
                       const char *expected)
{
    unsigned long expected_length;
    int ok;

    expected_length = (unsigned long)strlen(expected);
    ok = status == B32_STRING_OK && text != (char *)0 &&
         length == expected_length &&
         (length == 0UL || memcmp(text, expected, (size_t)length) == 0);
    if (!ok) {
        fail_test(name, "unexpected string result");
    }
    b32_memory_free(text);
    return ok;
}

static void test_len_left_right(void)
{
    long number;
    char *text;
    unsigned long length;

    tests_run++;
    if (b32_string_len("BASIC-32", 8UL, &number) != B32_STRING_OK ||
        number != 8L) {
        fail_test("LEN", "incorrect byte length");
    }
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_left("BASIC-32", 8UL, 5L, &text, &length);
        expect_text("LEFT$", status, text, length, "BASIC");
    }
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_right("BASIC-32", 8UL, 2L, &text, &length);
        if (!expect_text("RIGHT$", status, text, length, "32")) {
            return;
        }
    }
}

static void test_mid_and_instr(void)
{
    char *text;
    unsigned long length;
    long position;

    tests_run++;
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_mid("BASIC-32", 8UL, 2L, 1, 3L,
                                &text, &length);
        expect_text("MID$", status, text, length, "ASI");
    }
    if (b32_string_instr(1L, "BASIC-32", 8UL, "32", 2UL,
                         &position) != B32_STRING_OK || position != 7L) {
        fail_test("INSTR", "two-argument search returned wrong position");
    }
    if (b32_string_instr(4L, "BASIC-32", 8UL, "IC", 2UL,
                         &position) != B32_STRING_OK || position != 4L) {
        fail_test("INSTR start", "three-argument search returned wrong position");
    }
}

static void test_chr_asc_str_val(void)
{
    char *text;
    unsigned long length;
    long number;

    tests_run++;
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_chr(65L, &text, &length);
        expect_text("CHR$", status, text, length, "A");
    }
    if (b32_string_asc("Z", 1UL, &number) != B32_STRING_OK || number != 90L) {
        fail_test("ASC", "incorrect first byte");
    }
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_str(-2147483648L, &text, &length);
        expect_text("STR$", status, text, length, "-2147483648");
    }
    if (b32_string_val("  -123  ", 8UL, &number) != B32_STRING_OK ||
        number != -123L) {
        fail_test("VAL", "signed conversion failed");
    }
}

static void test_space_string_and_errors(void)
{
    char *text;
    unsigned long length;
    long number;

    tests_run++;
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_space(3L, &text, &length);
        expect_text("SPACE$", status, text, length, "   ");
    }
    text = (char *)0;
    length = 0UL;
    {
        B32_STRING_STATUS status;
        status = b32_string_repeat(4L, 'x', &text, &length);
        expect_text("STRING$", status, text, length, "xxxx");
    }
    if (b32_string_val("2147483648", 10UL, &number) != B32_STRING_OVERFLOW) {
        fail_test("VAL overflow", "out-of-range number was accepted");
    }
    if (b32_string_val("12x", 3UL, &number) != B32_STRING_INVALID_NUMBER) {
        fail_test("VAL invalid", "trailing non-digit was accepted");
    }
    if (b32_string_asc("", 0UL, &number) != B32_STRING_INVALID_ARGUMENT) {
        fail_test("ASC empty", "empty string was accepted");
    }
    if (b32_string_mid("ABC", 3UL, 0L, 0, 0L, &text, &length) !=
        B32_STRING_INVALID_ARGUMENT) {
        fail_test("MID invalid start", "zero-based start was accepted");
    }
    if (b32_string_mid("ABC", 3UL, 1L, 1, -1L, &text, &length) !=
        B32_STRING_INVALID_ARGUMENT) {
        fail_test("MID negative count", "negative length was accepted");
    }
}


static void test_case_trim_and_reverse(void)
{
    char *text;
    unsigned long length;
    B32_STRING_STATUS status;

    tests_run++;
    text = (char *)0;
    length = 0UL;
    status = b32_string_case("MiXeD", 5UL, 1, &text, &length);
    expect_text("UCASE$", status, text, length, "MIXED");
    text = (char *)0;
    length = 0UL;
    status = b32_string_case("MiXeD", 5UL, 0, &text, &length);
    expect_text("LCASE$", status, text, length, "mixed");
    text = (char *)0;
    length = 0UL;
    status = b32_string_trim("  x  ", 5UL, 1, 0, &text, &length);
    expect_text("LTRIM$", status, text, length, "x  ");
    text = (char *)0;
    length = 0UL;
    status = b32_string_trim("  x  ", 5UL, 0, 1, &text, &length);
    expect_text("RTRIM$", status, text, length, "  x");
    text = (char *)0;
    length = 0UL;
    status = b32_string_trim("  x  ", 5UL, 1, 1, &text, &length);
    expect_text("TRIM$", status, text, length, "x");
    text = (char *)0;
    length = 0UL;
    status = b32_string_reverse("BASIC", 5UL, &text, &length);
    expect_text("REVERSE$", status, text, length, "CISAB");
}


static void test_base_formatting(void)
{
    char *text;
    unsigned long length;
    B32_STRING_STATUS status;

    tests_run++;
    text = (char *)0;
    length = 0UL;
    status = b32_string_format_base(255L, 16U, &text, &length);
    expect_text("HEX$", status, text, length, "FF");
    text = (char *)0;
    length = 0UL;
    status = b32_string_format_base(64L, 8U, &text, &length);
    expect_text("OCT$", status, text, length, "100");
    text = (char *)0;
    length = 0UL;
    status = b32_string_format_base(-5L, 2U, &text, &length);
    expect_text("BIN$", status, text, length, "-101");
}

static void test_base_parsing(void)
{
    long value;

    tests_run++;
    if (b32_string_parse_base("FF", 2UL, 16U, &value) != B32_STRING_OK ||
        value != 255L ||
        b32_string_parse_base("100", 3UL, 8U, &value) != B32_STRING_OK ||
        value != 64L ||
        b32_string_parse_base("-101", 4UL, 2U, &value) != B32_STRING_OK ||
        value != -5L) {
        fail_test("HEXVAL/OCTVAL/BINVAL", "base conversion was incorrect");
    }
    if (b32_string_parse_base("", 0UL, 16U, &value) !=
        B32_STRING_INVALID_NUMBER ||
        b32_string_parse_base("1G", 2UL, 16U, &value) !=
        B32_STRING_INVALID_NUMBER ||
        b32_string_parse_base("80000000", 8UL, 16U, &value) !=
        B32_STRING_OVERFLOW) {
        fail_test("base parsing errors", "invalid or overflowing number accepted");
    }
}

int main(void)
{
    test_len_left_right();
    test_mid_and_instr();
    test_chr_asc_str_val();
    test_space_string_and_errors();
    test_case_trim_and_reverse();
    test_base_formatting();
    test_base_parsing();
    if (failures != 0UL) {
        printf("FAIL: %lu of %lu string runtime test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu string runtime test groups completed.\n", tests_run);
    return 0;
}
