#include "video.h"

#include <stdio.h>
#include <stdlib.h>

static int ansi_clear(void *context)
{
    (void)context;
    if (fputs("\033[2J\033[H", stdout) == EOF) {
        return 0;
    }
    return (fflush(stdout) == EOF) ? 0 : 1;
}

static int ansi_locate(void *context, unsigned long row,
                       unsigned long column)
{
    (void)context;
    if (printf("\033[%lu;%luH", row, column) < 0) {
        return 0;
    }
    return (fflush(stdout) == EOF) ? 0 : 1;
}

static int ansi_color_code(int color, int foreground)
{
    static const int ansi_palette[16] = {
        0, 4, 2, 6, 1, 5, 3, 7,
        8, 12, 10, 14, 9, 13, 11, 15
    };
    int mapped;
    int base;

    if (color < 0 || color > 15) {
        return -1;
    }
    mapped = ansi_palette[color];
    if (mapped < 8) {
        base = foreground ? 30 : 40;
        return base + mapped;
    }
    base = foreground ? 90 : 100;
    return base + (mapped - 8);
}

static int ansi_set_color(void *context, int foreground, int background)
{
    int foreground_code;
    int background_code;

    (void)context;
    foreground_code = ansi_color_code(foreground, 1);
    background_code = ansi_color_code(background, 0);
    if (foreground_code < 0 || background_code < 0) {
        return 0;
    }
    if (printf("\033[%d;%dm", foreground_code, background_code) < 0) {
        return 0;
    }
    return (fflush(stdout) == EOF) ? 0 : 1;
}

static int parse_dimension(const char *text, unsigned long *value)
{
    unsigned long result;
    unsigned long digit;

    if (text == (const char *)0 || *text == '\0') {
        return 0;
    }
    result = 0UL;
    while (*text != '\0') {
        if (*text < '0' || *text > '9') {
            return 0;
        }
        digit = (unsigned long)(*text - '0');
        if (result > (10000UL - digit) / 10UL) {
            return 0;
        }
        result = result * 10UL + digit;
        text++;
    }
    if (result == 0UL || result > 10000UL) {
        return 0;
    }
    *value = result;
    return 1;
}

static int ansi_get_size(void *context, unsigned long *rows,
                         unsigned long *columns)
{
    unsigned long parsed_rows;
    unsigned long parsed_columns;
    const char *environment_value;

    (void)context;
    if (rows == (unsigned long *)0 || columns == (unsigned long *)0) {
        return 0;
    }

    /* ANSI escape sequences do not provide a portable, synchronous size
       query. Respect common environment settings and use 25x80 otherwise. */
    parsed_rows = 25UL;
    parsed_columns = 80UL;
    environment_value = getenv("LINES");
    if (parse_dimension(environment_value, &parsed_rows)) {
        /* Environment value accepted. */
    }
    environment_value = getenv("COLUMNS");
    if (parse_dimension(environment_value, &parsed_columns)) {
        /* Environment value accepted. */
    }
    *rows = parsed_rows;
    *columns = parsed_columns;
    return 1;
}

void b32_video_init_ansi(B32_VIDEO *video)
{
    if (video != (B32_VIDEO *)0) {
        video->context = (void *)0;
        video->clear = ansi_clear;
        video->locate = ansi_locate;
        video->set_color = ansi_set_color;
        video->get_size = ansi_get_size;
    }
}
