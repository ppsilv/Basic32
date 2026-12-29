#include "console.h"

int b32_console_write(B32_CONSOLE *console, const char *text,
                      unsigned long length)
{
    if (console == (B32_CONSOLE *)0 ||
        console->write == (B32_CONSOLE_WRITE_FN)0 ||
        (text == (const char *)0 && length != 0UL)) {
        return 0;
    }
    return console->write(console->context, text, length);
}

int b32_console_newline(B32_CONSOLE *console)
{
    if (console == (B32_CONSOLE *)0 ||
        console->newline == (B32_CONSOLE_NEWLINE_FN)0) {
        return 0;
    }
    return console->newline(console->context);
}

int b32_console_tab(B32_CONSOLE *console)
{
    if (console == (B32_CONSOLE *)0 ||
        console->tab == (B32_CONSOLE_TAB_FN)0) {
        return 0;
    }
    return console->tab(console->context);
}

int b32_console_read_char(B32_CONSOLE *console)
{
    if (console == (B32_CONSOLE *)0 ||
        console->read_char == (B32_CONSOLE_READ_CHAR_FN)0) {
        return -2;
    }
    return console->read_char(console->context);
}
