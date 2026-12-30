#ifndef BASIC32_CLOCK_H
#define BASIC32_CLOCK_H

/*
 * BASIC-32 clock abstraction (ANSI C89).
 *
 * TIMER is represented as whole seconds since local midnight (0..86399).
 * DATE$ uses MM-DD-YYYY and TIME$ uses HH:MM:SS. Backends write a
 * NUL-terminated string into the caller-provided buffer and report its
 * byte length, excluding the terminator.
 */

typedef int (*B32_CLOCK_TIMER_FN)(void *context, long *seconds);
typedef int (*B32_CLOCK_TEXT_FN)(void *context, char *buffer,
                                 unsigned long capacity,
                                 unsigned long *length);
typedef int (*B32_CLOCK_SEED_FN)(void *context, unsigned long *seed);

typedef struct {
    void *context;
    B32_CLOCK_TIMER_FN timer_seconds;
    B32_CLOCK_TEXT_FN date_string;
    B32_CLOCK_TEXT_FN time_string;
    B32_CLOCK_SEED_FN random_seed;
} B32_CLOCK;

void b32_clock_init_posix(B32_CLOCK *clock_service);
int b32_clock_get_timer(B32_CLOCK *clock_service, long *seconds);
int b32_clock_get_date(B32_CLOCK *clock_service, char *buffer,
                       unsigned long capacity, unsigned long *length);
int b32_clock_get_time(B32_CLOCK *clock_service, char *buffer,
                       unsigned long capacity, unsigned long *length);
int b32_clock_get_seed(B32_CLOCK *clock_service, unsigned long *seed);

#endif
