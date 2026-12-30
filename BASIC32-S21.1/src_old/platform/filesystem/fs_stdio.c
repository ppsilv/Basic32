#include "fs.h"

#include <stdio.h>
#include <limits.h>

static int stdio_open(void *context, const char *path,
                      B32_FS_MODE mode, void **handle)
{
    FILE *file;
    const char *file_mode;

    (void)context;
    file = (FILE *)0;
    switch (mode) {
        case B32_FS_MODE_INPUT:
            file_mode = "r";
            break;
        case B32_FS_MODE_OUTPUT:
            file_mode = "w";
            break;
        case B32_FS_MODE_APPEND:
            file_mode = "a";
            break;
        case B32_FS_MODE_BINARY:
            file_mode = "r+b";
            break;
        case B32_FS_MODE_BINARY_OUTPUT:
            file_mode = "w+b";
            break;
        case B32_FS_MODE_BINARY_INPUT:
            file_mode = "rb";
            break;
        default:
            return 0;
    }
    file = fopen(path, file_mode);
    if (file == (FILE *)0 && mode == B32_FS_MODE_BINARY) {
        file = fopen(path, "w+b");
    }
    if (file == (FILE *)0) {
        return 0;
    }
    *handle = (void *)file;
    return 1;
}

static int stdio_close(void *context, void *handle)
{
    (void)context;
    return (fclose((FILE *)handle) == 0) ? 1 : 0;
}

static long stdio_read(void *context, void *handle,
                       unsigned char *buffer, unsigned long length)
{
    size_t count;
    unsigned long request;

    (void)context;
    request = (length > 4096UL) ? 4096UL : length;
    count = fread(buffer, 1U, (size_t)request, (FILE *)handle);
    if (count == 0U && ferror((FILE *)handle)) {
        return -1L;
    }
    return (long)count;
}

static int stdio_write(void *context, void *handle,
                       const unsigned char *buffer, unsigned long length)
{
    size_t count;
    unsigned long offset;
    unsigned long chunk;

    (void)context;
    offset = 0UL;
    while (offset < length) {
        chunk = length - offset;
        if (chunk > 4096UL) {
            chunk = 4096UL;
        }
        count = fwrite(buffer + offset, 1U, (size_t)chunk, (FILE *)handle);
        if (count != (size_t)chunk) {
            return 0;
        }
        offset += chunk;
    }
    return 1;
}

static int stdio_seek(void *context, void *handle, unsigned long offset)
{
    (void)context;
    if (offset > (unsigned long)LONG_MAX) {
        return 0;
    }
    return (fseek((FILE *)handle, (long)offset, SEEK_SET) == 0) ? 1 : 0;
}

static int stdio_tell(void *context, void *handle, unsigned long *offset)
{
    long position;

    (void)context;
    position = ftell((FILE *)handle);
    if (position < 0L) {
        return 0;
    }
    *offset = (unsigned long)position;
    return 1;
}

static int stdio_eof(void *context, void *handle, int *at_eof)
{
    int character;
    long position;

    (void)context;
    position = ftell((FILE *)handle);
    if (position < 0L ||
        fseek((FILE *)handle, position, SEEK_SET) != 0) {
        return 0;
    }
    character = fgetc((FILE *)handle);
    if (character == EOF) {
        if (ferror((FILE *)handle)) {
            return 0;
        }
        *at_eof = 1;
        clearerr((FILE *)handle);
        return 1;
    }
    if (ungetc(character, (FILE *)handle) == EOF) {
        return 0;
    }
    *at_eof = 0;
    return 1;
}

void b32_filesystem_init_stdio(B32_FILESYSTEM *filesystem)
{
    if (filesystem == (B32_FILESYSTEM *)0) {
        return;
    }
    filesystem->context = (void *)0;
    filesystem->open = stdio_open;
    filesystem->close = stdio_close;
    filesystem->read = stdio_read;
    filesystem->write = stdio_write;
    filesystem->seek = stdio_seek;
    filesystem->tell = stdio_tell;
    filesystem->eof = stdio_eof;
}
