#include <stdio.h>
#include <string.h>

#include "console.h"

typedef struct {
    const char *input;
    unsigned long input_offset;
    char output[64];
    unsigned long output_length;
} TEST_CONTEXT;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static int test_write(void *context, const char *text, unsigned long length)
{
    TEST_CONTEXT *test;

    test = (TEST_CONTEXT *)context;
    if (length > 63UL - test->output_length) {
        return 0;
    }
    if (length > 0UL) {
        memcpy(test->output + test->output_length, text, (size_t)length);
    }
    test->output_length += length;
    test->output[test->output_length] = '\0';
    return 1;
}

static int test_newline(void *context)
{
    return test_write(context, "\n", 1UL);
}

static int test_tab(void *context)
{
    return test_write(context, "\t", 1UL);
}

static int test_read_char(void *context)
{
    TEST_CONTEXT *test;

    test = (TEST_CONTEXT *)context;
    if (test->input == (const char *)0 ||
        test->input[test->input_offset] == '\0') {
        return -1;
    }
    return (unsigned char)test->input[test->input_offset++];
}

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void test_console_dispatch(void)
{
    TEST_CONTEXT context;
    B32_CONSOLE console;

    tests_run++;
    memset(&context, 0, sizeof(context));
    context.input = "AB";
    console.context = &context;
    console.write = test_write;
    console.newline = test_newline;
    console.tab = test_tab;
    console.read_char = test_read_char;

    if (!b32_console_write(&console, "OUT", 3UL) ||
        !b32_console_tab(&console) || !b32_console_newline(&console) ||
        strcmp(context.output, "OUT\t\n") != 0) {
        fail_test("console dispatch", "output callbacks were not dispatched");
    }
    if (b32_console_read_char(&console) != 'A' ||
        b32_console_read_char(&console) != 'B' ||
        b32_console_read_char(&console) != -1) {
        fail_test("console dispatch", "input callback sequence was incorrect");
    }
}

static void test_missing_input_callback(void)
{
    B32_CONSOLE console;

    tests_run++;
    memset(&console, 0, sizeof(console));
    if (b32_console_read_char(&console) != -2) {
        fail_test("missing input callback", "missing callback did not report error");
    }
}

static void test_missing_output_callbacks(void)
{
    B32_CONSOLE console;

    tests_run++;
    memset(&console, 0, sizeof(console));
    if (b32_console_write(&console, "X", 1UL) ||
        b32_console_newline(&console) || b32_console_tab(&console)) {
        fail_test("missing output callbacks", "missing callback was accepted");
    }
}

int main(void)
{
    test_console_dispatch();
    test_missing_input_callback();
    test_missing_output_callbacks();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu console test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu console test groups completed.\n", tests_run);
    return 0;
}
