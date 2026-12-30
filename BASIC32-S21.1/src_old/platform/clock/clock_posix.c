#include "clock.h"

#include <time.h>
#include <stddef.h>

static int posix_local_time(struct tm *result)
{
    time_t current;
    struct tm *local;

    current = time((time_t *)0);
    local = localtime(&current);
    if (local == (struct tm *)0 || result == (struct tm *)0) {
        return 0;
    }
    *result = *local;
    return 1;
}

static int posix_timer(void *context, long *seconds)
{
    struct tm local;

    (void)context;
    if (seconds == (long *)0 || !posix_local_time(&local)) {
        return 0;
    }
    *seconds = (long)local.tm_hour * 3600L +
               (long)local.tm_min * 60L + (long)local.tm_sec;
    return 1;
}

static int posix_format(void *context, const char *format,
                        char *buffer, unsigned long capacity,
                        unsigned long *length)
{
    struct tm local;
    size_t count;

    (void)context;
    if (buffer == (char *)0 || capacity == 0UL ||
        length == (unsigned long *)0 || !posix_local_time(&local)) {
        return 0;
    }
    count = strftime(buffer, (size_t)capacity, format, &local);
    if (count == 0U) {
        buffer[0] = '\0';
        return 0;
    }
    *length = (unsigned long)count;
    return 1;
}

static int posix_date(void *context, char *buffer,
                      unsigned long capacity, unsigned long *length)
{
    return posix_format(context, "%m-%d-%Y", buffer, capacity, length);
}

static int posix_time(void *context, char *buffer,
                      unsigned long capacity, unsigned long *length)
{
    return posix_format(context, "%H:%M:%S", buffer, capacity, length);
}

static int posix_seed(void *context, unsigned long *seed)
{
    time_t current;
    clock_t ticks;
    unsigned long value;

    (void)context;
    if (seed == (unsigned long *)0) {
        return 0;
    }
    current = time((time_t *)0);
    ticks = clock();
    value = (unsigned long)current;
    if (ticks != (clock_t)-1) {
        value ^= ((unsigned long)ticks << 7);
    }
    value ^= (value >> 11);
    value &= 0x7fffffffUL;
    if (value == 0UL) {
        value = 1UL;
    }
    *seed = value;
    return 1;
}

void b32_clock_init_posix(B32_CLOCK *clock_service)
{
    if (clock_service == (B32_CLOCK *)0) {
        return;
    }
    clock_service->context = (void *)0;
    clock_service->timer_seconds = posix_timer;
    clock_service->date_string = posix_date;
    clock_service->time_string = posix_time;
    clock_service->random_seed = posix_seed;
}
