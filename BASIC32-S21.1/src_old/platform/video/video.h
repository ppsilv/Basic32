#ifndef BASIC32_VIDEO_H
#define BASIC32_VIDEO_H

/*
 * BASIC-32 video abstraction.
 *
 * The compiler and VM use only this interface. Terminal escape sequences,
 * native console APIs and hardware-specific operations belong in a backend.
 * Rows and columns are one-based. BASIC-32 color values are 0..15.
 */

typedef int (*B32_VIDEO_CLEAR_FN)(void *context);
typedef int (*B32_VIDEO_LOCATE_FN)(void *context,
                                   unsigned long row,
                                   unsigned long column);
typedef int (*B32_VIDEO_SET_COLOR_FN)(void *context,
                                      int foreground,
                                      int background);
typedef int (*B32_VIDEO_GET_SIZE_FN)(void *context,
                                     unsigned long *rows,
                                     unsigned long *columns);

typedef struct {
    void *context;
    B32_VIDEO_CLEAR_FN clear;
    B32_VIDEO_LOCATE_FN locate;
    B32_VIDEO_SET_COLOR_FN set_color;
    B32_VIDEO_GET_SIZE_FN get_size;
} B32_VIDEO;

/* Reference backend using ANSI terminal control sequences and stdio. */
void b32_video_init_ansi(B32_VIDEO *video);

int b32_video_clear(B32_VIDEO *video);
int b32_video_locate(B32_VIDEO *video, unsigned long row,
                     unsigned long column);
int b32_video_set_color(B32_VIDEO *video, int foreground, int background);
int b32_video_get_size(B32_VIDEO *video, unsigned long *rows,
                       unsigned long *columns);

#endif
