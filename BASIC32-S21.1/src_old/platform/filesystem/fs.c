#include "fs.h"

int b32_fs_open(B32_FILESYSTEM *filesystem, const char *path,
                B32_FS_MODE mode, void **handle)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->open == (B32_FS_OPEN_FN)0 || path == (const char *)0 ||
        handle == (void **)0) {
        return 0;
    }
    *handle = (void *)0;
    return filesystem->open(filesystem->context, path, mode, handle);
}

int b32_fs_close(B32_FILESYSTEM *filesystem, void *handle)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->close == (B32_FS_CLOSE_FN)0 || handle == (void *)0) {
        return 0;
    }
    return filesystem->close(filesystem->context, handle);
}

long b32_fs_read(B32_FILESYSTEM *filesystem, void *handle,
                 unsigned char *buffer, unsigned long length)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->read == (B32_FS_READ_FN)0 || handle == (void *)0 ||
        (buffer == (unsigned char *)0 && length > 0UL)) {
        return -1L;
    }
    return filesystem->read(filesystem->context, handle, buffer, length);
}

int b32_fs_write(B32_FILESYSTEM *filesystem, void *handle,
                 const unsigned char *buffer, unsigned long length)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->write == (B32_FS_WRITE_FN)0 || handle == (void *)0 ||
        (buffer == (const unsigned char *)0 && length > 0UL)) {
        return 0;
    }
    return filesystem->write(filesystem->context, handle, buffer, length);
}

int b32_fs_seek(B32_FILESYSTEM *filesystem, void *handle,
                unsigned long offset)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->seek == (B32_FS_SEEK_FN)0 || handle == (void *)0) {
        return 0;
    }
    return filesystem->seek(filesystem->context, handle, offset);
}

int b32_fs_tell(B32_FILESYSTEM *filesystem, void *handle,
                unsigned long *offset)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->tell == (B32_FS_TELL_FN)0 || handle == (void *)0 ||
        offset == (unsigned long *)0) {
        return 0;
    }
    return filesystem->tell(filesystem->context, handle, offset);
}

int b32_fs_eof(B32_FILESYSTEM *filesystem, void *handle, int *at_eof)
{
    if (filesystem == (B32_FILESYSTEM *)0 ||
        filesystem->eof == (B32_FS_EOF_FN)0 || handle == (void *)0 ||
        at_eof == (int *)0) {
        return 0;
    }
    return filesystem->eof(filesystem->context, handle, at_eof);
}
