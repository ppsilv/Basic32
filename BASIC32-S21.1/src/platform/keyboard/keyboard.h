#ifndef BASIC32_KEYBOARD_H
#define BASIC32_KEYBOARD_H

/*
 * BASIC-32 keyboard abstraction (ANSI C89).
 *
 * poll returns 1 when one byte was received, 0 when no key is available,
 * and -1 on an input/backend error. The caller owns the byte buffer.
 * Platform-specific nonblocking terminal handling belongs in a backend.
 */

typedef int (*B32_KEYBOARD_POLL_FN)(void *context,
                                    unsigned char *key);

typedef struct {
    void *context;
    B32_KEYBOARD_POLL_FN poll_key;
} B32_KEYBOARD;

void b32_keyboard_init_posix(B32_KEYBOARD *keyboard);
int b32_keyboard_poll(B32_KEYBOARD *keyboard, unsigned char *key);

#endif
