#include "clock.h"

int b32_clock_get_timer(B32_CLOCK *clock_service, long *seconds)
{
    if (clock_service == (B32_CLOCK *)0 || seconds == (long *)0 ||
        clock_service->timer_seconds == (B32_CLOCK_TIMER_FN)0) {
        return 0;
    }
    return clock_service->timer_seconds(clock_service->context, seconds);
}

int b32_clock_get_date(B32_CLOCK *clock_service, char *buffer,
                       unsigned long capacity, unsigned long *length)
{
    if (clock_service == (B32_CLOCK *)0 || buffer == (char *)0 ||
        capacity == 0UL || length == (unsigned long *)0 ||
        clock_service->date_string == (B32_CLOCK_TEXT_FN)0) {
        return 0;
    }
    *length = 0UL;
    buffer[0] = '\0';
    if (!clock_service->date_string(clock_service->context, buffer,
                                    capacity, length)) {
        buffer[0] = '\0';
        *length = 0UL;
        return 0;
    }
    if (*length >= capacity || buffer[*length] != '\0') {
        buffer[0] = '\0';
        *length = 0UL;
        return 0;
    }
    return 1;
}

int b32_clock_get_time(B32_CLOCK *clock_service, char *buffer,
                       unsigned long capacity, unsigned long *length)
{
    if (clock_service == (B32_CLOCK *)0 || buffer == (char *)0 ||
        capacity == 0UL || length == (unsigned long *)0 ||
        clock_service->time_string == (B32_CLOCK_TEXT_FN)0) {
        return 0;
    }
    *length = 0UL;
    buffer[0] = '\0';
    if (!clock_service->time_string(clock_service->context, buffer,
                                    capacity, length)) {
        buffer[0] = '\0';
        *length = 0UL;
        return 0;
    }
    if (*length >= capacity || buffer[*length] != '\0') {
        buffer[0] = '\0';
        *length = 0UL;
        return 0;
    }
    return 1;
}

int b32_clock_get_seed(B32_CLOCK *clock_service, unsigned long *seed)
{
    if (clock_service == (B32_CLOCK *)0 || seed == (unsigned long *)0 ||
        clock_service->random_seed == (B32_CLOCK_SEED_FN)0) {
        return 0;
    }
    return clock_service->random_seed(clock_service->context, seed);
}
