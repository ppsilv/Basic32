#ifndef BASIC32_DRIVER_H
#define BASIC32_DRIVER_H

#include "console.h"
#include "video.h"
#include "fs.h"
#include "clock.h"
#include "keyboard.h"

typedef struct {
    const char *source_path;
    const char *output_path;
    int input_bytecode;
    int compile_only;
    int verbose;
    int dump_bytecode;
    int debug;
} B32_DRIVER_OPTIONS;

typedef enum {
    B32_DRIVER_OK = 0,
    B32_DRIVER_INPUT_ERROR = 1,
    B32_DRIVER_COMPILE_ERROR = 2,
    B32_DRIVER_RUNTIME_ERROR = 3
} B32_DRIVER_RESULT;

/*
 * Compile and optionally execute one BASIC-32 source file.
 * Source access is performed only through B32_FILESYSTEM. Console and video
 * operations are performed only through their platform abstractions.
 */
B32_DRIVER_RESULT b32_driver_run(const B32_DRIVER_OPTIONS *options,
                                 const B32_CONSOLE *console,
                                 const B32_VIDEO *video,
                                 B32_FILESYSTEM *filesystem,
                                 const B32_CLOCK *clock_service,
                                 const B32_KEYBOARD *keyboard);

#endif
