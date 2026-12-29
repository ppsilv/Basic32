#include <stdio.h>
#include <string.h>

#include "video.h"

typedef struct {
    unsigned long clear_count;
    unsigned long rows;
    unsigned long columns;
    unsigned long row;
    unsigned long column;
    int foreground;
    int background;
} TEST_VIDEO_CONTEXT;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static int test_clear(void *context)
{
    TEST_VIDEO_CONTEXT *state;
    state = (TEST_VIDEO_CONTEXT *)context;
    state->clear_count++;
    return 1;
}

static int test_locate(void *context, unsigned long row,
                       unsigned long column)
{
    TEST_VIDEO_CONTEXT *state;
    state = (TEST_VIDEO_CONTEXT *)context;
    state->row = row;
    state->column = column;
    return 1;
}

static int test_set_color(void *context, int foreground, int background)
{
    TEST_VIDEO_CONTEXT *state;
    state = (TEST_VIDEO_CONTEXT *)context;
    state->foreground = foreground;
    state->background = background;
    return 1;
}

static int test_get_size(void *context, unsigned long *rows,
                         unsigned long *columns)
{
    TEST_VIDEO_CONTEXT *state;
    state = (TEST_VIDEO_CONTEXT *)context;
    *rows = state->rows;
    *columns = state->columns;
    return 1;
}

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void test_video_dispatch(void)
{
    TEST_VIDEO_CONTEXT state;
    B32_VIDEO video;
    unsigned long rows;
    unsigned long columns;

    tests_run++;
    memset(&state, 0, sizeof(state));
    state.rows = 25UL;
    state.columns = 80UL;
    video.context = &state;
    video.clear = test_clear;
    video.locate = test_locate;
    video.set_color = test_set_color;
    video.get_size = test_get_size;

    rows = 0UL;
    columns = 0UL;
    if (!b32_video_clear(&video) ||
        !b32_video_locate(&video, 7UL, 19UL) ||
        !b32_video_set_color(&video, 15, 4) ||
        !b32_video_get_size(&video, &rows, &columns)) {
        fail_test("video dispatch", "video callback failed");
        return;
    }
    if (state.clear_count != 1UL || state.row != 7UL ||
        state.column != 19UL || state.foreground != 15 ||
        state.background != 4 || rows != 25UL || columns != 80UL) {
        fail_test("video dispatch", "callback arguments or values were incorrect");
    }
}

static void test_video_parameter_validation(void)
{
    TEST_VIDEO_CONTEXT state;
    B32_VIDEO video;

    tests_run++;
    memset(&state, 0, sizeof(state));
    video.context = &state;
    video.clear = test_clear;
    video.locate = test_locate;
    video.set_color = test_set_color;
    video.get_size = test_get_size;

    if (b32_video_locate(&video, 0UL, 1UL) ||
        b32_video_locate(&video, 1UL, 0UL) ||
        b32_video_set_color(&video, -1, 0) ||
        b32_video_set_color(&video, 0, 16)) {
        fail_test("video parameter validation", "invalid parameter was accepted");
    }
}

static void test_missing_video_callbacks(void)
{
    B32_VIDEO video;
    unsigned long rows;
    unsigned long columns;

    tests_run++;
    memset(&video, 0, sizeof(video));
    rows = 0UL;
    columns = 0UL;
    if (b32_video_clear(&video) ||
        b32_video_locate(&video, 1UL, 1UL) ||
        b32_video_set_color(&video, 1, 0) ||
        b32_video_get_size(&video, &rows, &columns)) {
        fail_test("missing video callbacks", "missing callback was accepted");
    }
}

static void test_ansi_backend_reports_dimensions(void)
{
    B32_VIDEO video;
    unsigned long rows;
    unsigned long columns;

    tests_run++;
    b32_video_init_ansi(&video);
    rows = 0UL;
    columns = 0UL;
    if (!b32_video_get_size(&video, &rows, &columns) ||
        rows == 0UL || columns == 0UL) {
        fail_test("ANSI backend dimensions", "ANSI backend did not report usable dimensions");
    }
}

static void test_zero_size_is_rejected(void)
{
    TEST_VIDEO_CONTEXT state;
    B32_VIDEO video;
    unsigned long rows;
    unsigned long columns;

    tests_run++;
    memset(&state, 0, sizeof(state));
    state.rows = 0UL;
    state.columns = 80UL;
    video.context = &state;
    video.clear = test_clear;
    video.locate = test_locate;
    video.set_color = test_set_color;
    video.get_size = test_get_size;
    rows = 0UL;
    columns = 0UL;
    if (b32_video_get_size(&video, &rows, &columns)) {
        fail_test("zero video size", "zero row count was accepted");
    }
}

int main(void)
{
    test_video_dispatch();
    test_video_parameter_validation();
    test_missing_video_callbacks();
    test_ansi_backend_reports_dimensions();
    test_zero_size_is_rejected();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu video test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu video test groups completed.\n", tests_run);
    return 0;
}
