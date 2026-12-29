#include "keyboard.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const unsigned char *keys;
    unsigned long count;
    unsigned long offset;
    int fail;
} TEST_KEYBOARD_STATE;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static int fake_poll(void *context, unsigned char *key)
{
    TEST_KEYBOARD_STATE *state;
    state = (TEST_KEYBOARD_STATE *)context;
    if (state->fail) {
        return -1;
    }
    if (state->offset >= state->count) {
        return 0;
    }
    *key = state->keys[state->offset++];
    return 1;
}

static void fail(const char *name)
{
    failures++;
    printf("FAIL: %s\n", name);
}

static void test_keyboard_dispatch(void)
{
    static const unsigned char keys[] = { 'A', 'Z' };
    TEST_KEYBOARD_STATE state;
    B32_KEYBOARD keyboard;
    unsigned char key;

    tests_run++;
    state.keys = keys;
    state.count = 2UL;
    state.offset = 0UL;
    state.fail = 0;
    keyboard.context = &state;
    keyboard.poll_key = fake_poll;
    if (b32_keyboard_poll(&keyboard, &key) != 1 || key != 'A' ||
        b32_keyboard_poll(&keyboard, &key) != 1 || key != 'Z' ||
        b32_keyboard_poll(&keyboard, &key) != 0) {
        fail("keyboard poll dispatch");
    }
}

static void test_keyboard_error(void)
{
    TEST_KEYBOARD_STATE state;
    B32_KEYBOARD keyboard;
    unsigned char key;

    tests_run++;
    memset(&state, 0, sizeof(state));
    state.fail = 1;
    keyboard.context = &state;
    keyboard.poll_key = fake_poll;
    if (b32_keyboard_poll(&keyboard, &key) != -1) {
        fail("keyboard error propagation");
    }
}

static void test_missing_backend(void)
{
    B32_KEYBOARD keyboard;
    unsigned char key;

    tests_run++;
    memset(&keyboard, 0, sizeof(keyboard));
    if (b32_keyboard_poll(&keyboard, &key) != -1 ||
        b32_keyboard_poll((B32_KEYBOARD *)0, &key) != -1 ||
        b32_keyboard_poll(&keyboard, (unsigned char *)0) != -1) {
        fail("missing keyboard backend");
    }
}

static void test_posix_backend_initialization(void)
{
    B32_KEYBOARD keyboard;

    tests_run++;
    b32_keyboard_init_posix(&keyboard);
    if (keyboard.poll_key == (B32_KEYBOARD_POLL_FN)0) {
        fail("POSIX keyboard initialization");
    }
}

int main(void)
{
    test_keyboard_dispatch();
    test_keyboard_error();
    test_missing_backend();
    test_posix_backend_initialization();
    if (failures != 0UL) {
        printf("FAIL: %lu of %lu keyboard test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu keyboard test groups completed.\n", tests_run);
    return 0;
}
