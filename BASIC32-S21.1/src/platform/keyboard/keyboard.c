#include "keyboard.h"

int b32_keyboard_poll(B32_KEYBOARD *keyboard, unsigned char *key)
{
    if (keyboard == (B32_KEYBOARD *)0 || key == (unsigned char *)0 ||
        keyboard->poll_key == (B32_KEYBOARD_POLL_FN)0) {
        return -1;
    }
    return keyboard->poll_key(keyboard->context, key);
}
