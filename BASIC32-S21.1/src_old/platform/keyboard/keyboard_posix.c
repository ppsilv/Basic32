#define _POSIX_C_SOURCE 200809L

#include "keyboard.h"

#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>

static int posix_poll_key(void *context, unsigned char *key)
{
    fd_set read_set;
    struct timeval timeout;
    struct termios original_mode;
    struct termios raw_mode;
    int terminal;
    int have_mode;
    int ready;
    int result;
    ssize_t count;

    (void)context;
    if (key == (unsigned char *)0) {
        return -1;
    }
    terminal = isatty(STDIN_FILENO);
    have_mode = 0;
    if (terminal && tcgetattr(STDIN_FILENO, &original_mode) == 0) {
        raw_mode = original_mode;
        raw_mode.c_lflag &= (tcflag_t)~(ICANON | ECHO);
        raw_mode.c_cc[VMIN] = 0;
        raw_mode.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw_mode) != 0) {
            return -1;
        }
        have_mode = 1;
    }

    FD_ZERO(&read_set);
    FD_SET(STDIN_FILENO, &read_set);
    timeout.tv_sec = 0;
    timeout.tv_usec = 0;
    ready = select(STDIN_FILENO + 1, &read_set,
                   (fd_set *)0, (fd_set *)0, &timeout);
    if (ready < 0 && errno == EINTR) {
        ready = 0;
    }
    if (ready < 0) {
        result = -1;
    } else if (ready == 0) {
        result = 0;
    } else {
        count = read(STDIN_FILENO, key, 1U);
        if (count == 1) {
            result = 1;
        } else if (count == 0) {
            result = 0;
        } else if (errno == EINTR || errno == EAGAIN) {
            result = 0;
        } else {
            result = -1;
        }
    }
    if (have_mode && tcsetattr(STDIN_FILENO, TCSANOW, &original_mode) != 0) {
        return -1;
    }
    return result;
}

void b32_keyboard_init_posix(B32_KEYBOARD *keyboard)
{
    if (keyboard == (B32_KEYBOARD *)0) {
        return;
    }
    keyboard->context = (void *)0;
    keyboard->poll_key = posix_poll_key;
}
