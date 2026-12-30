#include "driver.h"

#include "console.h"
#include "video.h"
#include "fs.h"
#include "keyboard.h"
#include "version.h"

#include <string.h>

static void write_text(B32_CONSOLE *console, const char *text)
{
    if (text != (const char *)0) {
        (void)b32_console_write(console, text, (unsigned long)strlen(text));
    }
}

static void write_line(B32_CONSOLE *console, const char *text)
{
    write_text(console, text);
    (void)b32_console_newline(console);
}

static int has_b32_extension(const char *path)
{
    unsigned long length;
    const char *suffix;
    unsigned long i;
    int a;
    int b;

    length = (unsigned long)strlen(path);
    if (length < 4UL) {
        return 0;
    }
    suffix = path + length - 4UL;
    if (suffix[0] != '.') {
        return 0;
    }
    for (i = 1UL; i < 4UL; i++) {
        a = (unsigned char)suffix[i];
        b = (unsigned char)"b32"[i - 1UL];
        if (a >= 'A' && a <= 'Z') {
            a = a - 'A' + 'a';
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

static void print_help(B32_CONSOLE *console)
{
    write_line(console, "BASIC-32 compiler and virtual machine");
    write_line(console, "Usage: basic32 [options] program.bas|program.b32");
    write_line(console, "");
    write_line(console, "Options:");
    write_line(console, "  -c, --compile-only   compile source to a .b32 file");
    write_line(console, "  -o FILE.b32          choose compiled bytecode output path");
    write_line(console, "  -v, --verbose        show compilation and execution phases");
    write_line(console, "  --dump-bytecode      display generated or loaded bytecode");
    write_line(console, "  -g, --debug          start the interactive BASIC debugger");
    write_line(console, "  -h, --help           display this help");
    write_line(console, "  --version            display version information");
    write_line(console, "");
    write_line(console, "A .b32 file is loaded and executed without recompiling source.");
}

int main(int argc, char **argv)
{
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;
    B32_KEYBOARD keyboard;
    B32_DRIVER_OPTIONS options;
    const char *source_path;
    int i;
    int show_help;
    int show_version;

    b32_console_init_stdio(&console);
    b32_video_init_ansi(&video);
    b32_filesystem_init_stdio(&filesystem);
    b32_clock_init_posix(&clock_service);
    b32_keyboard_init_posix(&keyboard);

    options.source_path = (const char *)0;
    options.output_path = (const char *)0;
    options.input_bytecode = 0;
    options.compile_only = 0;
    options.verbose = 0;
    options.dump_bytecode = 0;
    options.debug = 0;
    source_path = (const char *)0;
    show_help = 0;
    show_version = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0 ||
            strcmp(argv[i], "--compile-only") == 0) {
            options.compile_only = 1;
        } else if (strcmp(argv[i], "-v") == 0 ||
                   strcmp(argv[i], "--verbose") == 0) {
            options.verbose = 1;
        } else if (strcmp(argv[i], "--dump-bytecode") == 0) {
            options.dump_bytecode = 1;
        } else if (strcmp(argv[i], "-g") == 0 ||
                   strcmp(argv[i], "--debug") == 0) {
            options.debug = 1;
        } else if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc || options.output_path != (const char *)0) {
                write_line(&console, "basic32: -o requires one output path");
                return 2;
            }
            i++;
            options.output_path = argv[i];
        } else if (strcmp(argv[i], "-h") == 0 ||
                   strcmp(argv[i], "--help") == 0) {
            show_help = 1;
        } else if (strcmp(argv[i], "--version") == 0) {
            show_version = 1;
        } else if (argv[i][0] == '-') {
            write_text(&console, "basic32: unknown option: ");
            write_line(&console, argv[i]);
            return 2;
        } else if (source_path == (const char *)0) {
            source_path = argv[i];
        } else {
            write_line(&console, "basic32: only one source file may be specified");
            return 2;
        }
    }

    if (show_version) {
        write_line(&console, "BASIC-32 Copyright(C) 2026,2027 pdsilva(aka pgordao)");
        write_text(&console, "BASIC-32 Version "); 
        write_line(&console, B32_VERSION_STRING);
        return 0;
    }
    if (show_help) {
        print_help(&console);
        return 0;
    }
    if (source_path == (const char *)0) {
        print_help(&console);
        return 2;
    }

    options.source_path = source_path;
    options.input_bytecode = has_b32_extension(source_path);
    if (options.output_path != (const char *)0 && !options.compile_only) {
        write_line(&console, "basic32: -o requires -c");
        return 2;
    }
    return (int)b32_driver_run(&options, &console, &video, &filesystem,
                               &clock_service, &keyboard);
}
