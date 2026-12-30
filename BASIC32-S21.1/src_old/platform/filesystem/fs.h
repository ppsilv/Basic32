#ifndef BASIC32_FS_H
#define BASIC32_FS_H

/*
 * BASIC-32 filesystem abstraction (ANSI C89).
 * Platform-specific file APIs must remain inside filesystem backends.
 *
 * read(): returns number of bytes read, 0 at EOF, -1 on error.
 * seek(): offset is zero-based from beginning of file.
 * tell(): returns zero-based byte offset.
 */

typedef enum {
    B32_FS_MODE_INPUT = 1,
    B32_FS_MODE_OUTPUT,
    B32_FS_MODE_APPEND,
    B32_FS_MODE_BINARY,
    B32_FS_MODE_BINARY_OUTPUT,
    B32_FS_MODE_BINARY_INPUT
} B32_FS_MODE;

typedef int (*B32_FS_OPEN_FN)(void *context, const char *path,
                              B32_FS_MODE mode, void **handle);
typedef int (*B32_FS_CLOSE_FN)(void *context, void *handle);
typedef long (*B32_FS_READ_FN)(void *context, void *handle,
                               unsigned char *buffer,
                               unsigned long length);
typedef int (*B32_FS_WRITE_FN)(void *context, void *handle,
                               const unsigned char *buffer,
                               unsigned long length);
typedef int (*B32_FS_SEEK_FN)(void *context, void *handle,
                              unsigned long offset);
typedef int (*B32_FS_TELL_FN)(void *context, void *handle,
                              unsigned long *offset);
typedef int (*B32_FS_EOF_FN)(void *context, void *handle, int *at_eof);

typedef struct {
    void *context;
    B32_FS_OPEN_FN open;
    B32_FS_CLOSE_FN close;
    B32_FS_READ_FN read;
    B32_FS_WRITE_FN write;
    B32_FS_SEEK_FN seek;
    B32_FS_TELL_FN tell;
    B32_FS_EOF_FN eof;
} B32_FILESYSTEM;

void b32_filesystem_init_stdio(B32_FILESYSTEM *filesystem);
int b32_fs_open(B32_FILESYSTEM *filesystem, const char *path,
                B32_FS_MODE mode, void **handle);
int b32_fs_close(B32_FILESYSTEM *filesystem, void *handle);
long b32_fs_read(B32_FILESYSTEM *filesystem, void *handle,
                 unsigned char *buffer, unsigned long length);
int b32_fs_write(B32_FILESYSTEM *filesystem, void *handle,
                 const unsigned char *buffer, unsigned long length);
int b32_fs_seek(B32_FILESYSTEM *filesystem, void *handle,
                unsigned long offset);
int b32_fs_tell(B32_FILESYSTEM *filesystem, void *handle,
                unsigned long *offset);
int b32_fs_eof(B32_FILESYSTEM *filesystem, void *handle, int *at_eof);

#endif
