#include "clock.h"

#include <stdio.h>
#include <string.h>

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

typedef struct {
    long timer_value;
    const char *date_value;
    const char *time_value;
    unsigned long seed_value;
} TEST_CLOCK_STATE;

static int test_timer(void *context, long *seconds)
{
    TEST_CLOCK_STATE *state;
    state = (TEST_CLOCK_STATE *)context;
    *seconds = state->timer_value;
    return 1;
}

static int copy_clock_text(const char *source, char *buffer,
                           unsigned long capacity, unsigned long *length)
{
    unsigned long size;
    size = (unsigned long)strlen(source);
    if (capacity <= size) return 0;
    memcpy(buffer, source, (size_t)size + 1U);
    *length = size;
    return 1;
}

static int test_date(void *context, char *buffer,
                     unsigned long capacity, unsigned long *length)
{
    TEST_CLOCK_STATE *state;
    state = (TEST_CLOCK_STATE *)context;
    return copy_clock_text(state->date_value, buffer, capacity, length);
}

static int test_time(void *context, char *buffer,
                     unsigned long capacity, unsigned long *length)
{
    TEST_CLOCK_STATE *state;
    state = (TEST_CLOCK_STATE *)context;
    return copy_clock_text(state->time_value, buffer, capacity, length);
}

static int test_seed(void *context, unsigned long *seed)
{
    TEST_CLOCK_STATE *state;
    state = (TEST_CLOCK_STATE *)context;
    *seed = state->seed_value;
    return 1;
}

static void fail(const char *name)
{
    failures++;
    printf("FAIL: %s\n", name);
}

static void test_clock_dispatch(void)
{
    TEST_CLOCK_STATE state;
    B32_CLOCK clock_service;
    long seconds;
    char buffer[32];
    unsigned long length;
    unsigned long seed;

    tests_run++;
    state.timer_value = 86399L;
    state.date_value = "12-28-2026";
    state.time_value = "23:59:59";
    state.seed_value = 123456UL;
    clock_service.context = &state;
    clock_service.timer_seconds = test_timer;
    clock_service.date_string = test_date;
    clock_service.time_string = test_time;
    clock_service.random_seed = test_seed;

    if (!b32_clock_get_timer(&clock_service, &seconds) || seconds != 86399L) {
        fail("clock timer dispatch");
    }
    if (!b32_clock_get_date(&clock_service, buffer,
                            (unsigned long)sizeof(buffer), &length) ||
        strcmp(buffer, "12-28-2026") != 0 || length != 10UL) {
        fail("clock date dispatch");
    }
    if (!b32_clock_get_time(&clock_service, buffer,
                            (unsigned long)sizeof(buffer), &length) ||
        strcmp(buffer, "23:59:59") != 0 || length != 8UL) {
        fail("clock time dispatch");
    }
    if (!b32_clock_get_seed(&clock_service, &seed) || seed != 123456UL) {
        fail("clock seed dispatch");
    }
}

static void test_missing_service_fails(void)
{
    B32_CLOCK clock_service;
    long seconds;
    unsigned long seed;

    tests_run++;
    memset(&clock_service, 0, sizeof(clock_service));
    if (b32_clock_get_timer(&clock_service, &seconds) ||
        b32_clock_get_seed(&clock_service, &seed)) {
        fail("missing clock service");
    }
}

static void test_null_arguments_fail(void)
{
    B32_CLOCK clock_service;
    long seconds;

    tests_run++;
    memset(&clock_service, 0, sizeof(clock_service));
    if (b32_clock_get_timer((B32_CLOCK *)0, &seconds) ||
        b32_clock_get_timer(&clock_service, (long *)0) ||
        b32_clock_get_date(&clock_service, (char *)0, 10UL,
                           (unsigned long *)0)) {
        fail("null clock arguments");
    }
}


static int bad_date(void *context, char *buffer,
                    unsigned long capacity, unsigned long *length)
{
    (void)context;
    if (capacity == 0UL) return 0;
    buffer[0] = 'X';
    *length = capacity;
    return 1;
}

static void test_malformed_backend_text_is_rejected(void)
{
    B32_CLOCK clock_service;
    char buffer[8];
    unsigned long length;

    tests_run++;
    memset(&clock_service, 0, sizeof(clock_service));
    clock_service.date_string = bad_date;
    if (b32_clock_get_date(&clock_service, buffer,
                           (unsigned long)sizeof(buffer), &length)) {
        fail("malformed backend text");
    }
}

static void test_posix_backend_contract(void)
{
    B32_CLOCK clock_service;
    long seconds;
    unsigned long length;
    unsigned long seed;
    char buffer[32];

    tests_run++;
    b32_clock_init_posix(&clock_service);
    if (!b32_clock_get_timer(&clock_service, &seconds) ||
        seconds < 0L || seconds > 86399L) {
        fail("POSIX TIMER range");
    }
    if (!b32_clock_get_date(&clock_service, buffer,
                            (unsigned long)sizeof(buffer), &length) ||
        length != 10UL || buffer[2] != '-' || buffer[5] != '-') {
        fail("POSIX DATE$ format");
    }
    if (!b32_clock_get_time(&clock_service, buffer,
                            (unsigned long)sizeof(buffer), &length) ||
        length != 8UL || buffer[2] != ':' || buffer[5] != ':') {
        fail("POSIX TIME$ format");
    }
    if (!b32_clock_get_seed(&clock_service, &seed) || seed == 0UL) {
        fail("POSIX random seed");
    }
}

int main(void)
{
    test_clock_dispatch();
    test_missing_service_fails();
    test_null_arguments_fail();
    test_malformed_backend_text_is_rejected();
    test_posix_backend_contract();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu clock test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu clock test groups completed.\n", tests_run);
    return 0;
}
