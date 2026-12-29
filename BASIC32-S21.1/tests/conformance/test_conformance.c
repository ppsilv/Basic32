#include "driver.h"

#include "console.h"
#include "video.h"
#include "fs.h"

#include <stdio.h>
#include <string.h>

#define CAPTURE_CAPACITY 65536UL

typedef struct {
    char output[CAPTURE_CAPACITY];
    unsigned long length;
    int overflow;
} CONFORMANCE_CAPTURE;

typedef struct {
    const char *source_path;
    const char *expected_output;
    const char *id;
} CONFORMANCE_CASE;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static int capture_write(void *context, const char *text,
                         unsigned long length)
{
    CONFORMANCE_CAPTURE *capture;

    capture = (CONFORMANCE_CAPTURE *)context;
    if (length > CAPTURE_CAPACITY - capture->length - 1UL) {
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
    (void)context;
    return -1;
}

static void capture_reset(CONFORMANCE_CAPTURE *capture)
{
    memset(capture, 0, sizeof(*capture));
}

static void setup_platform(CONFORMANCE_CAPTURE *capture,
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

static void setup_options(B32_DRIVER_OPTIONS *options, const char *path)
{
    options->source_path = path;
    options->output_path = (const char *)0;
    options->input_bytecode = 0;
    options->compile_only = 0;
    options->verbose = 0;
    options->dump_bytecode = 0;
    options->debug = 0;
}

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int run_case_source(const CONFORMANCE_CASE *test_case)
{
    CONFORMANCE_CAPTURE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    capture_reset(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, test_case->source_path);
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        strcmp(capture.output, test_case->expected_output) != 0) {
        return 0;
    }
    return 1;
}

static int run_case_bytecode(const CONFORMANCE_CASE *test_case,
                             const char *bytecode_path)
{
    CONFORMANCE_CAPTURE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    capture_reset(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, test_case->source_path);
    options.output_path = bytecode_path;
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK) {
        return 0;
    }

    capture_reset(&capture);
    setup_options(&options, bytecode_path);
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        strcmp(capture.output, test_case->expected_output) != 0) {
        return 0;
    }
    return 1;
}

static void check_case(const CONFORMANCE_CASE *test_case)
{
    char bytecode_path[128];

    tests_run++;
    if (!run_case_source(test_case)) {
        fail_test(test_case->id,
                  "source execution output differs from the conformance result");
    }

    sprintf(bytecode_path, "build/conformance_%s.b32", test_case->id);
    tests_run++;
    if (!run_case_bytecode(test_case, bytecode_path)) {
        fail_test(test_case->id,
                  "compiled bytecode output differs from the conformance result");
    }
}

static int run_existing_bytecode(const char *bytecode_path,
                                 const char *expected_output)
{
    CONFORMANCE_CAPTURE capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;

    capture_reset(&capture);
    setup_platform(&capture, &console, &video, &filesystem);
    setup_options(&options, bytecode_path);
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    if (result != B32_DRIVER_OK || capture.overflow ||
        strcmp(capture.output, expected_output) != 0) {
        return 0;
    }
    return 1;
}

static void test_legacy_v1_3_execution(void)
{
    static const char expected[] =
        "RANGE\nBASIC-32\nbasic-32\nleft  \n  right\nboth\nCISAB\n";

    tests_run++;
    if (!run_existing_bytecode(
            "tests/bytecode/fixtures/stage17_v1_3.b32", expected)) {
        fail_test("legacy v1.3 execution",
                  "B32C 1.3 fixture did not produce the expected output");
    }
}

static void test_current_v1_4_execution(void)
{
    static const char expected[] =
        "GCD = 6\nLCM = 36\nCLAMP = 30\nISODD = -1\nISEVEN = -1\n"
        "HEX = FF\nOCT = 100\nBIN = 1101\nHEXVAL = 255\n"
        "OCTVAL = 64\nBINVAL = 13\n";

    tests_run++;
    if (!run_existing_bytecode(
            "tests/bytecode/fixtures/stage19_v1_4.b32", expected)) {
        fail_test("legacy v1.4 execution",
                  "B32C 1.4 fixture did not produce the expected output");
    }
}

static void test_mandelbrot_roundtrip(void)
{
    CONFORMANCE_CAPTURE source_capture;
    CONFORMANCE_CAPTURE compile_capture;
    CONFORMANCE_CAPTURE bytecode_capture;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_DRIVER_OPTIONS options;
    B32_DRIVER_RESULT result;
    unsigned long i;
    unsigned long line_length;
    unsigned long line_count;
    const char *bytecode_path;

    bytecode_path = "build/conformance_mandel.b32";
    capture_reset(&source_capture);
    setup_platform(&source_capture, &console, &video, &filesystem);
    setup_options(&options, "examples/mandel.bas");
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    tests_run++;
    if (result != B32_DRIVER_OK || source_capture.overflow) {
        fail_test("Mandelbrot line-numbered loops",
                  "source execution failed");
        return;
    }

    line_length = 0UL;
    line_count = 0UL;
    for (i = 0UL; i < source_capture.length; i++) {
        if (source_capture.output[i] == '\n') {
            if (line_length != 78UL) {
                fail_test("Mandelbrot line-numbered loops",
                          "rendered line does not contain 78 columns");
                return;
            }
            line_count++;
            line_length = 0UL;
        } else {
            if ((unsigned char)source_capture.output[i] < 32U ||
                (unsigned char)source_capture.output[i] > 126U) {
                fail_test("Mandelbrot line-numbered loops",
                          "rendered output contains a non-printable byte");
                return;
            }
            line_length++;
        }
    }
    if (line_count != 24UL || line_length != 0UL) {
        fail_test("Mandelbrot line-numbered loops",
                  "expected exactly 24 complete rows");
        return;
    }

    capture_reset(&compile_capture);
    setup_platform(&compile_capture, &console, &video, &filesystem);
    setup_options(&options, "examples/mandel.bas");
    options.output_path = bytecode_path;
    options.compile_only = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    tests_run++;
    if (result != B32_DRIVER_OK) {
        fail_test("Mandelbrot bytecode roundtrip",
                  "could not compile Mandelbrot to bytecode");
        return;
    }

    capture_reset(&bytecode_capture);
    setup_platform(&bytecode_capture, &console, &video, &filesystem);
    setup_options(&options, bytecode_path);
    options.input_bytecode = 1;
    result = b32_driver_run(&options, &console, &video, &filesystem,
                            (const B32_CLOCK *)0, (const B32_KEYBOARD *)0);
    tests_run++;
    if (result != B32_DRIVER_OK || bytecode_capture.overflow ||
        strcmp(source_capture.output, bytecode_capture.output) != 0) {
        fail_test("Mandelbrot bytecode roundtrip",
                  "bytecode output differs from source execution");
    }
}

int main(void)
{
    static const CONFORMANCE_CASE cases[] = {
        {
            "examples/hello.bas",
            "OLA MUNDO!\n",
            "hello"
        },
        {
            "examples/recursion.bas",
            "120\n",
            "recursion"
        },
        {
            "examples/arrays.bas",
            "VALUES: 15, 20, 30, 40\nNAMES: ANA, BIA, CAIO\n",
            "arrays"
        },
        {
            "examples/select_case.bas",
            "RANGE\n",
            "select_case"
        },
        {
            "examples/option_base.bas",
            "102030\n",
            "option_base"
        },
        {
            "examples/data.bas",
            "FIRST VALUES: 10, 20\nRESTORED VALUES: 10, 20\nBASIC-32\n",
            "data"
        },
        {
            "examples/stage17.bas",
            "RANGE\nBASIC-32\nbasic-32\nleft  \n  right\nboth\nCISAB\n",
            "stage17"
        },
        {
            "examples/stage19.bas",
            "GCD = 6\nLCM = 36\nCLAMP = 30\nISODD = -1\nISEVEN = -1\n"
            "HEX = FF\nOCT = 100\nBIN = 1101\nHEXVAL = 255\n"
            "OCTVAL = 64\nBINVAL = 13\n",
            "stage19"
        },
        {
            "examples/procedures.bas",
            "BASIC-32\n42\n",
            "procedures"
        },
        {
            "examples/parser_sample.bas",
            "TOTAL = 66\n",
            "parser_sample"
        },
        {
            "examples/inline_if.bas",
            "THEN-1\nTHEN-2\nAFTER INLINE IF\nTWO\n",
            "inline_if"
        },
        {
            "examples/line_numbered_loops.bas",
            "0,0;\n1,0;\n2,0;\n0,1;\n1,1;\n2,1;\n",
            "line_numbered_loops"
        },
        {
            "examples/fibo.bas",
            "0112358132134\n",
            "fibo"
        },
        {
            "examples/floating_point.bas",
            "2.1\n-1.0\n1.1\n12.5\n3.5\n2.0\n0.25\n2.1\n10.0\n3.5\n-2.25\nMIXED COMPARISON OK\n5.0\n2.5\n2.1\n9.0\n",
            "floating_point"
        },
    };
    unsigned long i;

    for (i = 0UL; i < (unsigned long)(sizeof(cases) / sizeof(cases[0])); i++) {
        check_case(&cases[i]);
    }
    test_legacy_v1_3_execution();
    test_current_v1_4_execution();
    test_mandelbrot_roundtrip();

    if (failures == 0UL) {
        printf("PASS: %lu BASIC conformance test groups completed.\n",
               tests_run);
        return 0;
    }
    printf("FAIL: %lu of %lu BASIC conformance test groups failed.\n",
           failures, tests_run);
    return 1;
}
