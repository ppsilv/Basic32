#include "console.h"

#include <stdio.h>

static int stdio_write(void *context, const char *text,
                       unsigned long length)
{
    size_t written;

    (void)context;
    if (length == 0UL) {
        return 1;
    }
    written = fwrite(text, 1U, (size_t)length, stdout);
    return ((unsigned long)written == length) ? 1 : 0;
}

static int stdio_newline(void *context)
{
    (void)context;
    return (fputc('\n', stdout) == EOF) ? 0 : 1;
}

static int stdio_tab(void *context)
{
    (void)context;
    return (fputc('\t', stdout) == EOF) ? 0 : 1;
}

static int stdio_read_char(void *context)
{
    int character;

    (void)context;
    character = fgetc(stdin);
    if (character == EOF) {
        return ferror(stdin) ? -2 : -1;
    }
    return character;
}

void b32_console_init_stdio(B32_CONSOLE *console)
{
    if (console != (B32_CONSOLE *)0) {
        console->context = (void *)0;
        console->write = stdio_write;
        console->newline = stdio_newline;
        console->tab = stdio_tab;
        console->read_char = stdio_read_char;
    }
}
