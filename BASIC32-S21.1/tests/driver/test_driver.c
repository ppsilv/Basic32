#include "driver.h"

#include "console.h"
#include "video.h"
#include "fs.h"

#include <stdio.h>
#include <string.h>

#define TEST_OUTPUT_CAPACITY 32768UL

typedef struct {
    char output[TEST_OUTPUT_CAPACITY];
    unsigned long length;
    int overflow;
    const char *input;
    unsigned long input_offset;
} DRIVER_TEST_CONSOLE;

typedef struct {
    unsigned char key;
    unsigned long calls;
} DRIVER_TEST_KEYBOARD;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static int capture_write(void *context, const char *text,
                         unsigned long length)
{
    DRIVER_TEST_CONSOLE *capture;

    capture = (DRIVER_TEST_CONSOLE *)context;
    if (length > TEST_OUTPUT_CAPACITY - capture->length - 1UL) {
        capture->overflow = 1;
        return 0;
    }
    memcpy(capture->output + capture->length, text, (size_t)length);
    capture->length += length;
    capture->output[capture->length] = '\0';
    return 1;
}

static int capture_newline(void *context)
{
    return capture_write(context, "\n", 1UL);
}

static int capture_tab(void *context)
{
    return capture_write(context, "\t", 1UL);
}

static int capture_read(void *context)
{
    DRIVER_TEST_CONSOLE *capture;
    int character;

    capture = (DRIVER_TEST_CONSOLE *)context;
    if (capture->input == (const char *)0 ||
        capture->input[capture->input_offset] == '\0') {
        return -1;
    }
    character = (unsigned char)capture->input[capture->input_offset];
    capture->input_offset++;
    return character;
}

static int capture_key(void *context, unsigned char *key)
{
    DRIVER_TEST_KEYBOARD *keyboard;

    keyboard = (DRIVER_TEST_KEYBOARD *)context;
    keyboard->calls++;
    *key = keyboard->key;
    return 1;
}

static void reset_capture(DRIVER_TEST_CONSOLE *capture)
{
    memset(capture, 0, sizeof(*capture));
}

static int contains_text(const char *text, const char *needle)
{
    return strstr(text, needle) != (char *)0;
}

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void setup_options(B32_DRIVER_OPTIONS *options, const char *path)
{
    options->source_path = path;
    options->output_path = (const char *)0;
    options->input_bytecode = 0;
    options->compile_only = 0;
    options->verbose = 0;
    options->dump_bytecode = 0;
    options->debug = 0;
    options->debug = 0;
}

static void setup_platform(DRIVER_TEST_CONSOLE *capture,
                           B32_CONSOLE *console,
                           B32_VIDEO *video,
                           B32_FILESYSTEM *filesystem)
{
    console->context = capture;
    console->write = capture_write;
    console->newline = capture_newline;
    console->tab = capture_tab;
    console->read_char = capture_read;
    b32_video_init_ansi(video);
    b32_filesystem_init_stdio(filesystem);
}

static void test_compile_and_execute(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/recursion.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || !contains_text(capture.output, "120") ||
        capture.overflow) {
        fail_test("compile and execute", "recursive example did not execute through the driver");
    }
}

static void test_compile_only(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/intrinsics.bas");
    options.output_path = "build/driver_compile_only.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK ||
        !contains_text(capture.output, "bytecode written to") ||
        contains_text(capture.output, "LEN = ")) {
        fail_test("compile only", "compile-only mode executed the BASIC program or did not report success");
    }
}

static void test_bytecode_dump(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/recursion.bas");
    options.output_path = "build/driver_dump.b32";
    options.compile_only = 1;
    options.dump_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK ||
        !contains_text(capture.output, "Bytecode listing") ||
        !contains_text(capture.output, "CALL_FUNCTION")) {
        fail_test("bytecode dump", "bytecode listing was not produced");
    }
}

static void test_compile_then_run_bytecode(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/recursion.bas");
    options.output_path = "build/driver_roundtrip.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        fail_test("compile then run bytecode", "source compilation did not create bytecode");
        return;
    }

    reset_capture(&capture);
    setup_options(&options, "build/driver_roundtrip.b32");
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || !contains_text(capture.output, "120") ||
        capture.overflow) {
        fail_test("compile then run bytecode", "serialized bytecode did not execute as the source program");
    }
}


static void test_compile_and_run_data_bytecode(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/data.bas");
    options.output_path = "build/driver_data_roundtrip.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        fail_test("compile and run DATA bytecode",
                  "source with DATA did not compile to bytecode");
        return;
    }

    reset_capture(&capture);
    setup_options(&options, "build/driver_data_roundtrip.b32");
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK ||
        !contains_text(capture.output, "FIRST VALUES: 10, 20") ||
        !contains_text(capture.output, "RESTORED VALUES: 10, 20") ||
        !contains_text(capture.output, "BASIC-32") || capture.overflow) {
        fail_test("compile and run DATA bytecode",
                  "DATA pool or RESTORE label did not survive .b32 roundtrip");
    }
}

static void test_source_open_error(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "build/file_that_does_not_exist.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_INPUT_ERROR ||
        !contains_text(capture.output, "cannot read source file")) {
        fail_test("source open error", "missing source file was not diagnosed");
    }
}

static void test_syntax_error(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/invalid_syntax.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_COMPILE_ERROR ||
        !contains_text(capture.output, "syntax error:") ||
        !contains_text(capture.output, "invalid_syntax.bas:") ||
        !contains_text(capture.output, "never closed") ||
        !contains_text(capture.output, "    | ")) {
        fail_test("syntax error", "syntax diagnostic did not include source excerpt and caret");
    }
}

static void test_semantic_error(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/semantic_error.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_COMPILE_ERROR ||
        !contains_text(capture.output, "semantic error:") ||
        !contains_text(capture.output, "semantic_error.bas:") ||
        !contains_text(capture.output, "VALUE = \"not an integer\"") ||
        !contains_text(capture.output, "    | ")) {
        fail_test("semantic error", "semantic diagnostic did not include source excerpt and caret");
    }
}

static void test_runtime_error(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/runtime_error.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_RUNTIME_ERROR ||
        !contains_text(capture.output, "runtime error: division by zero") ||
        !contains_text(capture.output, "runtime_error.bas:") ||
        !contains_text(capture.output, "VALUE = 10 / 0") ||
        !contains_text(capture.output, "    | ")) {
        fail_test("runtime error", "runtime diagnostic did not include source excerpt and caret");
    }
}

static void test_large_source(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/large_source.bas");
    options.output_path = "build/large_source.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "bytecode written to")) {
        fail_test("large source", "source larger than one filesystem read chunk failed");
    }
}

static void test_verbose_pipeline(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/recursion.bas");
    options.output_path = "build/driver_verbose.b32";
    options.compile_only = 1;
    options.verbose = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem, (const B32_CLOCK *)0,
                             (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK ||
        !contains_text(capture.output, "parsing source") ||
        !contains_text(capture.output, "semantic analysis") ||
        !contains_text(capture.output, "generated ")) {
        fail_test("verbose pipeline", "verbose compilation phases were not reported");
    }
}


static void test_stage16_bytecode_clock_and_branch_pipeline(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    b32_clock_init_posix(&clock_service);
    setup_options(&options, "examples/stage16.bas");
    options.output_path = "build/stage16_pipeline.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            &clock_service, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        fail_test("Stage 16 bytecode pipeline", "Stage 16 source did not compile");
        return;
    }

    reset_capture(&capture);
    setup_options(&options, "build/stage16_pipeline.b32");
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            &clock_service, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "BRANCH SECOND") ||
        !contains_text(capture.output, "GOSUB SECOND") ||
        !contains_text(capture.output, "RETURNED FROM ON GOSUB") ||
        !contains_text(capture.output, "DATE = ") ||
        !contains_text(capture.output, "TIME = ") ||
        !contains_text(capture.output, "TIMER = ")) {
        fail_test("Stage 16 bytecode pipeline",
                  "ON branches, RANDOMIZE or clock intrinsics failed after .b32 load");
    }
}


static void test_stage17_option_base_select_and_intrinsics_bytecode(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;
    char source_output[TEST_OUTPUT_CAPACITY];

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "examples/stage17.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow) {
        fail_test("Stage 17 source execution",
                  "SELECT CASE, OPTION BASE or string intrinsic source failed");
        return;
    }
    strcpy(source_output, capture.output);

    reset_capture(&capture);
    setup_options(&options, "examples/stage17.bas");
    options.output_path = "build/stage17_pipeline.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        fail_test("Stage 17 bytecode pipeline",
                  "Stage 17 source did not serialize to bytecode");
        return;
    }

    reset_capture(&capture);
    setup_options(&options, "build/stage17_pipeline.b32");
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        strcmp(source_output, capture.output) != 0) {
        fail_test("Stage 17 bytecode pipeline",
                  "serialized program output differed from BASIC source output");
    }
}

static void test_stage17_inkey_through_driver(void)
{
    DRIVER_TEST_CONSOLE capture;
    DRIVER_TEST_KEYBOARD keyboard_state;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_KEYBOARD keyboard;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    keyboard_state.key = 'K';
    keyboard_state.calls = 0UL;
    keyboard.context = &keyboard_state;
    keyboard.poll_key = capture_key;
    setup_options(&options, "examples/inkey.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, &keyboard);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "KEY=K") || keyboard_state.calls != 1UL) {
        fail_test("Stage 17 INKEY$ driver",
                  "keyboard callback was not connected through the driver");
    }
}


static void test_debugger_step_and_inspect(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    capture.input = "step\nprint A\ncontinue\n";
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/debugger.bas");
    options.debug = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "A = 10") ||
        !contains_text(capture.output, "30")) {
        fail_test("debugger step and inspect",
                  "step did not advance one BASIC statement or print local/global value");
    }
}

static void test_debugger_breakpoint(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    capture.input = "break 4\ncontinue\nprint A\ncontinue\n";
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/debugger.bas");
    options.debug = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "breakpoint set at line 4") ||
        !contains_text(capture.output, "Breakpoint hit.") ||
        !contains_text(capture.output, "A = 30")) {
        fail_test("debugger breakpoint",
                  "breakpoint did not stop at the requested source line");
    }
}



static void test_stage19_distribution_program_roundtrip(void)
{
    DRIVER_TEST_CONSOLE source_capture;
    DRIVER_TEST_CONSOLE bytecode_capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;
    char expected[TEST_OUTPUT_CAPACITY];

    tests_run++;
    reset_capture(&source_capture);
    setup_platform(&source_capture, &console, &video, &filesystem);
    setup_options(&options, "examples/stage19.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || source_capture.overflow) {
        fail_test("Stage 19 source execution", "source program did not execute");
        return;
    }
    strcpy(expected, source_capture.output);
    reset_capture(&bytecode_capture);
    setup_platform(&bytecode_capture, &console, &video, &filesystem);
    setup_options(&options, "examples/stage19.bas");
    options.output_path = "build/stage19_roundtrip.b32";
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        fail_test("Stage 19 bytecode compilation", "could not generate .b32 file");
        return;
    }
    reset_capture(&bytecode_capture);
    setup_platform(&bytecode_capture, &console, &video, &filesystem);
    setup_options(&options, "build/stage19_roundtrip.b32");
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || bytecode_capture.overflow ||
        strcmp(expected, bytecode_capture.output) != 0) {
        fail_test("Stage 19 bytecode execution",
                  "compiled bytecode output differed from source output");
    }
}

static void test_debugger_step_over_and_array_inspection(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    capture.input = "next\nnext\nnext\nnext\nnext\nnext\nprint ITEMS(1)\nprint NAMES$(1)\nprint RESULT\ncontinue\n";
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/debugger_advanced.bas");
    options.debug = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "  7 | PRINT RESULT") ||
        !contains_text(capture.output, "ITEMS(1) = 22") ||
        !contains_text(capture.output, "NAMES$(1) = \"HELLO\"") ||
        !contains_text(capture.output, "RESULT = 23")) {
        fail_test("debugger next and array inspection",
                  "next did not step over FUNCTION or array elements were not inspected");
    }
}

static void test_debugger_backtrace_and_finish(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    capture.input = "break 11\ncontinue\nbacktrace\nprint X\nprint ITEMS(1)\nfinish\nprint RESULT\ncontinue\n";
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/debugger_advanced.bas");
    options.debug = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        !contains_text(capture.output, "ADDONE [FUNCTION]") ||
        !contains_text(capture.output, "<main>") ||
        !contains_text(capture.output, "X = 22") ||
        !contains_text(capture.output, "ITEMS(1) = 22") ||
        !contains_text(capture.output, "RESULT = 23")) {
        fail_test("debugger backtrace and finish",
                  "call stack, local inspection or step-out failed");
    }
}

static void test_debugger_rejects_compile_only(void)
{
    DRIVER_TEST_CONSOLE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    tests_run++;
    reset_capture(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, "tests/driver/debugger.bas");
    options.debug = 1;
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_INPUT_ERROR ||
        !contains_text(capture.output, "debugger requires execution mode")) {
        fail_test("debugger compile-only rejection",
                  "debugger and compile-only modes were not rejected together");
    }
}

int main(void)
{
    test_compile_and_execute();
    test_compile_only();
    test_bytecode_dump();
    test_compile_then_run_bytecode();
    test_compile_and_run_data_bytecode();
    test_source_open_error();
    test_syntax_error();
    test_semantic_error();
    test_runtime_error();
    test_large_source();
    test_verbose_pipeline();
    test_stage16_bytecode_clock_and_branch_pipeline();
    test_stage17_option_base_select_and_intrinsics_bytecode();
    test_stage17_inkey_through_driver();
    test_stage19_distribution_program_roundtrip();
    test_debugger_step_and_inspect();
    test_debugger_breakpoint();
    test_debugger_step_over_and_array_inspection();
    test_debugger_backtrace_and_finish();
    test_debugger_rejects_compile_only();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu driver test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu driver test groups completed.\n", tests_run);
    return 0;
}
