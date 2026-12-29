#include "video.h"

int b32_video_clear(B32_VIDEO *video)
{
    if (video == (B32_VIDEO *)0 ||
        video->clear == (B32_VIDEO_CLEAR_FN)0) {
        return 0;
    }
    return video->clear(video->context);
}

int b32_video_locate(B32_VIDEO *video, unsigned long row,
                     unsigned long column)
{
    if (video == (B32_VIDEO *)0 ||
        video->locate == (B32_VIDEO_LOCATE_FN)0 ||
        row == 0UL || column == 0UL) {
        return 0;
    }
    return video->locate(video->context, row, column);
}

int b32_video_set_color(B32_VIDEO *video, int foreground, int background)
{
    if (video == (B32_VIDEO *)0 ||
        video->set_color == (B32_VIDEO_SET_COLOR_FN)0 ||
        foreground < 0 || foreground > 15 ||
        background < 0 || background > 15) {
        return 0;
    }
    return video->set_color(video->context, foreground, background);
}

int b32_video_get_size(B32_VIDEO *video, unsigned long *rows,
                       unsigned long *columns)
{
    if (video == (B32_VIDEO *)0 ||
        video->get_size == (B32_VIDEO_GET_SIZE_FN)0 ||
        rows == (unsigned long *)0 || columns == (unsigned long *)0) {
        return 0;
    }
    if (!video->get_size(video->context, rows, columns)) {
        return 0;
    }
    return (*rows > 0UL && *columns > 0UL) ? 1 : 0;
}
