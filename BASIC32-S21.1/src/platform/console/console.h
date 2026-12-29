#ifndef BASIC32_CONSOLE_H
#define BASIC32_CONSOLE_H

/*
 * Text-console abstraction.
 * Platform-specific terminal access belongs only in the backend module.
 *
 * read_char contract:
 *   0..255 : one byte read successfully
 *   -1     : end of input
 *   -2     : input error
 */

typedef int (*B32_CONSOLE_WRITE_FN)(void *context, const char *text,
                                   unsigned long length);
typedef int (*B32_CONSOLE_NEWLINE_FN)(void *context);
typedef int (*B32_CONSOLE_TAB_FN)(void *context);
typedef int (*B32_CONSOLE_READ_CHAR_FN)(void *context);

typedef struct {
    void *context;
    B32_CONSOLE_WRITE_FN write;
    B32_CONSOLE_NEWLINE_FN newline;
    B32_CONSOLE_TAB_FN tab;
    B32_CONSOLE_READ_CHAR_FN read_char;
} B32_CONSOLE;

void b32_console_init_stdio(B32_CONSOLE *console);
int b32_console_write(B32_CONSOLE *console, const char *text,
                      unsigned long length);
int b32_console_newline(B32_CONSOLE *console);
int b32_console_tab(B32_CONSOLE *console);
int b32_console_read_char(B32_CONSOLE *console);

#endif
