#include <stdio.h>
#include <string.h>

#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "codegen.h"
#include "vm.h"

#define OUTPUT_CAPACITY 2048UL

typedef struct {
    char text[OUTPUT_CAPACITY];
    unsigned long length;
} TEST_CONSOLE;

typedef struct {
    unsigned long clear_count;
    unsigned long locate_count;
    unsigned long rows;
    unsigned long columns;
    unsigned long last_row;
    unsigned long last_column;
    int foreground;
    int background;
    unsigned long color_count;
} TEST_VIDEO;

typedef struct {
    int status;
    unsigned char key;
    unsigned long calls;
} TEST_KEYBOARD_STATE;

static TEST_VIDEO fake_video_state;

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;
static const char *fake_input_source = "";
static unsigned long fake_input_offset = 0UL;
static int fake_input_error = 0;

static int fake_write(void *context, const char *text, unsigned long length)
{
    TEST_CONSOLE *output;

    output = (TEST_CONSOLE *)context;
    if (length > OUTPUT_CAPACITY - output->length) {
        return 0;
    }
    if (length > 0UL) {
        memcpy(output->text + output->length, text, (size_t)length);
    }
    output->length += length;
    output->text[output->length] = '\0';
    return 1;
}

static int fake_newline(void *context)
{
    return fake_write(context, "\n", 1UL);
}

static int fake_tab(void *context)
{
    return fake_write(context, "\t", 1UL);
}

static int fake_read_char(void *context)
{
    unsigned char character;

    (void)context;
    if (fake_input_error) {
        return -2;
    }
    if (fake_input_source == (const char *)0 ||
        fake_input_source[fake_input_offset] == '\0') {
        return -1;
    }
    character = (unsigned char)fake_input_source[fake_input_offset++];
    return (int)character;
}

static int fake_keyboard_poll(void *context, unsigned char *key)
{
    TEST_KEYBOARD_STATE *state;

    state = (TEST_KEYBOARD_STATE *)context;
    state->calls++;
    if (state->status == 1 && key != (unsigned char *)0) {
        *key = state->key;
    }
    return state->status;
}

static int fake_video_clear(void *context)
{
    TEST_VIDEO *video;
    video = (TEST_VIDEO *)context;
    video->clear_count++;
    return 1;
}

static int fake_video_locate(void *context, unsigned long row,
                             unsigned long column)
{
    TEST_VIDEO *video;
    video = (TEST_VIDEO *)context;
    video->locate_count++;
    video->last_row = row;
    video->last_column = column;
    return 1;
}

static int fake_video_set_color(void *context, int foreground, int background)
{
    TEST_VIDEO *video;
    video = (TEST_VIDEO *)context;
    video->color_count++;
    video->foreground = foreground;
    video->background = background;
    return 1;
}

static int fake_video_get_size(void *context, unsigned long *rows,
                               unsigned long *columns)
{
    TEST_VIDEO *video;
    video = (TEST_VIDEO *)context;
    *rows = video->rows;
    *columns = video->columns;
    return 1;
}

static void init_fake_video(B32_VIDEO *video)
{
    memset(&fake_video_state, 0, sizeof(fake_video_state));
    fake_video_state.rows = 30UL;
    fake_video_state.columns = 100UL;
    video->context = &fake_video_state;
    video->clear = fake_video_clear;
    video->locate = fake_video_locate;
    video->set_color = fake_video_set_color;
    video->get_size = fake_video_get_size;
}


static int fake_clock_timer(void *context, long *seconds)
{
    (void)context;
    *seconds = 45296L;
    return 1;
}

static int fake_clock_date(void *context, char *buffer,
                           unsigned long capacity, unsigned long *length)
{
    const char *value;
    (void)context;
    value = "12-28-2026";
    if (capacity < 11UL) return 0;
    memcpy(buffer, value, 11U);
    *length = 10UL;
    return 1;
}

static int fake_clock_time(void *context, char *buffer,
                           unsigned long capacity, unsigned long *length)
{
    const char *value;
    (void)context;
    value = "12:34:56";
    if (capacity < 9UL) return 0;
    memcpy(buffer, value, 9U);
    *length = 8UL;
    return 1;
}

static int fake_clock_seed(void *context, unsigned long *seed)
{
    (void)context;
    *seed = 98765UL;
    return 1;
}

static void init_fake_clock(B32_CLOCK *clock_service)
{
    clock_service->context = (void *)0;
    clock_service->timer_seconds = fake_clock_timer;
    clock_service->date_string = fake_clock_date;
    clock_service->time_string = fake_clock_time;
    clock_service->random_seed = fake_clock_seed;
}

static void set_fake_input(const char *input)
{
    fake_input_source = input;
    fake_input_offset = 0UL;
    fake_input_error = 0;
}

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int build_bytecode(const char *name, const char *source,
                          CODEGEN *codegen)
{
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    int ok;

    parser_init(&parser, source);
    program = (AST_NODE *)0;
    if (!parser_parse(&parser, &program)) {
        printf("  parser: %s at %lu:%lu\n",
               parser_error_string(parser.error),
               parser.error_line, parser.error_column);
        fail_test(name, "program did not parse");
        parser_destroy(&parser);
        return 0;
    }
    semantic_init(&semantic);
    if (!semantic_analyze(&semantic, program)) {
        printf("  semantic: %s at %lu:%lu\n",
               semantic_error_string(semantic.error),
               semantic.error_line, semantic.error_column);
        fail_test(name, "semantic analysis failed");
        semantic_destroy(&semantic);
        ast_destroy(program);
        parser_destroy(&parser);
        return 0;
    }
    codegen_init(codegen);
    ok = codegen_generate(codegen, program);
    if (!ok) {
        printf("  codegen: %s at %lu:%lu\n",
               codegen_error_string(codegen->error),
               codegen->error_line, codegen->error_column);
        fail_test(name, "bytecode generation failed");
        codegen_destroy(codegen);
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
    parser_destroy(&parser);
    return ok;
}

static int execute_source(const char *name, const char *source,
                          TEST_CONSOLE *output, B32_VM *vm,
                          CODEGEN *codegen)
{
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;

    memset(output, 0, sizeof(TEST_CONSOLE));
    console.context = output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode(name, source, codegen)) {
        return 0;
    }
    vm_init(vm, &codegen->bytecode, &console);
    init_fake_video(&video);
    vm_set_video(vm, &video);
    b32_filesystem_init_stdio(&filesystem);
    vm_set_filesystem(vm, &filesystem);
    init_fake_clock(&clock_service);
    vm_set_clock(vm, &clock_service);
    if (!vm_run(vm)) {
        printf("  VM: %s at bytecode %lu (source %lu:%lu)\n",
               vm_error_string(vm->error), vm->error_pc,
               vm->error_line, vm->error_column);
        fail_test(name, "VM execution failed");
        return 0;
    }
    return 1;
}

static int execute_source_with_keyboard(const char *name, const char *source,
                                        TEST_CONSOLE *output, B32_VM *vm,
                                        CODEGEN *codegen,
                                        TEST_KEYBOARD_STATE *keyboard_state)
{
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;
    B32_KEYBOARD keyboard;

    memset(output, 0, sizeof(TEST_CONSOLE));
    console.context = output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode(name, source, codegen)) {
        return 0;
    }
    vm_init(vm, &codegen->bytecode, &console);
    init_fake_video(&video);
    vm_set_video(vm, &video);
    b32_filesystem_init_stdio(&filesystem);
    vm_set_filesystem(vm, &filesystem);
    init_fake_clock(&clock_service);
    vm_set_clock(vm, &clock_service);
    keyboard.context = keyboard_state;
    keyboard.poll_key = fake_keyboard_poll;
    vm_set_keyboard(vm, &keyboard);
    if (!vm_run(vm)) {
        printf("  VM: %s at bytecode %lu (source %lu:%lu)\n",
               vm_error_string(vm->error), vm->error_pc,
               vm->error_line, vm->error_column);
        fail_test(name, "VM execution failed");
        return 0;
    }
    return 1;
}

static void cleanup_execution(B32_VM *vm, CODEGEN *codegen)
{
    vm_destroy(vm);
    codegen_destroy(codegen);
}

static void test_integer_arithmetic_and_output(void)
{
    static const char source[] =
        "A = 10 + 20 * 3\n"
        "PRINT A\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("integer arithmetic", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "70\n") != 0) {
        fail_test("integer arithmetic", "unexpected console output");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_dynamic_strings_and_concat(void)
{
    static const char source[] =
        "MSG$ = \"OLA\" + \" MUNDO\"\n"
        "PRINT MSG$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("dynamic strings", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "OLA MUNDO\n") != 0) {
        fail_test("dynamic strings", "string concatenation or output failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_for_loop_and_temporaries(void)
{
    static const char source[] =
        "TOTAL = 0\n"
        "FOR I = 1 TO 3\n"
        " TOTAL = TOTAL + I\n"
        "NEXT I\n"
        "PRINT TOTAL\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("FOR loop", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "6\n") != 0) {
        fail_test("FOR loop", "loop result was incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_if_else_and_conditional_jump(void)
{
    static const char source[] =
        "A = 5\n"
        "IF A > 3 THEN\n"
        " PRINT \"YES\"\n"
        "ELSE\n"
        " PRINT \"NO\"\n"
        "END IF\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("IF ELSE", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "YES\n") != 0) {
        fail_test("IF ELSE", "conditional branch selected wrong block");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_gosub_and_return(void)
{
    static const char source[] =
        "GOSUB 100\n"
        "PRINT \"OK\"\n"
        "END\n"
        "100: PRINT \"SUB\"\n"
        "RETURN\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("GOSUB RETURN", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "SUB\nOK\n") != 0) {
        fail_test("GOSUB RETURN", "GOSUB return address was incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_print_separators(void)
{
    static const char source[] =
        "PRINT 1; 2, 3\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("PRINT separators", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "12\t3\n") != 0) {
        fail_test("PRINT separators", "separator behavior was incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_integer_overflow(void)
{
    static const char source[] =
        "A = 2147483647 + 1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("integer overflow", source, &codegen)) {
        return;
    }
    {
        B32_CONSOLE console;
        console.context = &output;
        console.write = fake_write;
        console.newline = fake_newline;
        console.tab = fake_tab;
        console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
        vm_init(&vm, &codegen.bytecode, &console);
    }
    if (vm_run(&vm) || vm.error != VM_ERROR_INTEGER_OVERFLOW) {
        fail_test("integer overflow", "overflow was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_division_by_zero(void)
{
    static const char source[] =
        "A = 10 / 0\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("division by zero", source, &codegen)) {
        return;
    }
    {
        B32_CONSOLE console;
        console.context = &output;
        console.write = fake_write;
        console.newline = fake_newline;
        console.tab = fake_tab;
        console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
        vm_init(&vm, &codegen.bytecode, &console);
    }
    if (vm_run(&vm) || vm.error != VM_ERROR_DIVISION_BY_ZERO) {
        fail_test("division by zero", "division by zero was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_infinite_loop_step_limit(void)
{
    static const char source[] =
        "100: GOTO 100\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("step limit", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    vm_set_step_limit(&vm, 25UL);
    if (vm_run(&vm) || vm.error != VM_ERROR_STEP_LIMIT) {
        fail_test("step limit", "instruction step limit was not enforced");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_boolean_truth_values(void)
{
    static const char source[] =
        "A = (10 > 2) AND (3 < 4)\n"
        "PRINT A\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("boolean values", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "-1\n") != 0) {
        fail_test("boolean values", "TRUE was not represented as -1");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_power_and_division_semantics(void)
{
    static const char source[] =
        "A = 2 ^ 3\n"
        "B = -7 / 3\n"
        "C = -7 MOD 3\n"
        "PRINT A; B; C\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("power and division", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "8-2-1\n") != 0) {
        fail_test("power and division", "integer operator semantics were incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_select_case_dispatch(void)
{
    static const char source[] =
        "A = 2\n"
        "SELECT CASE A\n"
        "CASE 1\n"
        " PRINT 10\n"
        "CASE 2, 3\n"
        " PRINT 20\n"
        "CASE ELSE\n"
        " PRINT 0\n"
        "END SELECT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SELECT CASE", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "20\n") != 0) {
        fail_test("SELECT CASE", "CASE dispatch selected wrong branch");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_select_case_default_branch(void)
{
    static const char source[] =
        "A = 99\n"
        "SELECT CASE A\n"
        "CASE 1\n"
        " PRINT \"ONE\"\n"
        "CASE 2\n"
        " PRINT \"TWO\"\n"
        "CASE ELSE\n"
        " PRINT \"OTHER\"\n"
        "END SELECT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SELECT CASE default", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "OTHER\n") != 0) {
        fail_test("SELECT CASE default", "CASE ELSE was skipped or mismatched");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_select_case_ranges_and_is(void)
{
    static const char source[] =
        "A = 6\n"
        "SELECT CASE A\n"
        "CASE 1, 2\nPRINT \"SMALL\"\n"
        "CASE 3 TO 8\nPRINT \"RANGE\"\n"
        "CASE IS >= 10\nPRINT \"BIG\"\n"
        "CASE ELSE\nPRINT \"OTHER\"\n"
        "END SELECT\n"
        "A = 9\n"
        "SELECT CASE A\n"
        "CASE IS < 10\nPRINT \"LESS\"\n"
        "CASE ELSE\nPRINT \"NO\"\n"
        "END SELECT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SELECT CASE range and IS", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "RANGE\nLESS\n") != 0) {
        fail_test("SELECT CASE range and IS",
                  "range or relational CASE selected the wrong body");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_select_case_selector_evaluated_once(void)
{
    static const char source[] =
        "COUNT = 0\n"
        "FUNCTION GET_VALUE()\n"
        " GLOBAL COUNT\n"
        " COUNT = COUNT + 1\n"
        " GET_VALUE = 5\n"
        "END FUNCTION\n"
        "SELECT CASE GET_VALUE()\n"
        "CASE 5\nPRINT \"MATCH\"\n"
        "CASE ELSE\nPRINT \"NO\"\n"
        "END SELECT\n"
        "PRINT COUNT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SELECT CASE selector evaluated once", source,
                        &output, &vm, &codegen)) return;
    if (strcmp(output.text, "MATCH\n1\n") != 0) {
        fail_test("SELECT CASE selector evaluated once",
                  "selector expression was reevaluated");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_option_base_one_arrays(void)
{
    static const char source[] =
        "OPTION BASE 1\n"
        "DIM VALUES(3) AS INTEGER\n"
        "VALUES(1) = 10\n"
        "VALUES(2) = 20\n"
        "VALUES(3) = 30\n"
        "PRINT VALUES(1); VALUES(2); VALUES(3)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("OPTION BASE 1 arrays", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "102030\n") != 0) {
        fail_test("OPTION BASE 1 arrays", "array did not use one-based indices");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_option_base_applies_to_local_arrays(void)
{
    static const char source[] =
        "OPTION BASE 1\n"
        "SUB SHOW_VALUES\n"
        " DIM LOCAL_VALUES(2) AS INTEGER\n"
        " LOCAL_VALUES(1) = 11\n"
        " LOCAL_VALUES(2) = 22\n"
        " PRINT LOCAL_VALUES(1); LOCAL_VALUES(2)\n"
        "END SUB\n"
        "CALL SHOW_VALUES\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("OPTION BASE local arrays", source,
                        &output, &vm, &codegen)) return;
    if (strcmp(output.text, "1122\n") != 0) {
        fail_test("OPTION BASE local arrays",
                  "one-based bounds were not applied to local array frame");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_select_case_string_range(void)
{
    static const char source[] =
        "LETTER$ = \"M\"\n"
        "SELECT CASE LETTER$\n"
        "CASE \"A\" TO \"Z\"\nPRINT \"LETTER\"\n"
        "CASE IS > \"Z\"\nPRINT \"AFTER\"\n"
        "CASE ELSE\nPRINT \"OTHER\"\n"
        "END SELECT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SELECT CASE string range", source,
                        &output, &vm, &codegen)) return;
    if (strcmp(output.text, "LETTER\n") != 0) {
        fail_test("SELECT CASE string range",
                  "string range or relational comparison failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_option_base_one_rejects_zero_index(void)
{
    static const char source[] =
        "OPTION BASE 1\n"
        "DIM VALUES(2)\n"
        "PRINT VALUES(0)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    int ok;

    tests_run++;
    memset(&output, 0, sizeof(output));
    output.length = 0UL;
    if (!build_bytecode("OPTION BASE 1 lower-bound check", source, &codegen)) {
        return;
    }
    {
        B32_CONSOLE console;
        B32_VIDEO video;
        B32_FILESYSTEM filesystem;
        B32_CLOCK clock_service;
        console.context = &output;
        console.write = fake_write;
        console.newline = fake_newline;
        console.tab = fake_tab;
        console.read_char = fake_read_char;
        vm_init(&vm, &codegen.bytecode, &console);
        init_fake_video(&video);
        vm_set_video(&vm, &video);
        b32_filesystem_init_stdio(&filesystem);
        vm_set_filesystem(&vm, &filesystem);
        init_fake_clock(&clock_service);
        vm_set_clock(&vm, &clock_service);
        ok = vm_run(&vm);
    }
    if (ok || vm.error != VM_ERROR_ARRAY_BOUNDS) {
        fail_test("OPTION BASE 1 lower-bound check",
                  "index zero was not rejected for one-based array");
    }
    vm_destroy(&vm);
    codegen_destroy(&codegen);
}

static void test_additional_string_intrinsics(void)
{
    static const char source[] =
        "PRINT UCASE$(\"MiXeD\")\n"
        "PRINT LCASE$(\"MiXeD\")\n"
        "PRINT LTRIM$(\"  left  \")\n"
        "PRINT RTRIM$(\"  right  \")\n"
        "PRINT TRIM$(\"  both  \")\n"
        "PRINT REVERSE$(\"BASIC\")\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("additional string intrinsics", source,
                        &output, &vm, &codegen)) return;
    if (strcmp(output.text,
        "MIXED\nmixed\nleft  \n  right\nboth\nCISAB\n") != 0) {
        fail_test("additional string intrinsics",
                  "case, trim, or reverse intrinsic returned incorrect text");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_inkey_keyboard_error_is_reported(void)
{
    static const char source[] = "PRINT INKEY$\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    TEST_KEYBOARD_STATE state;
    B32_CONSOLE console;
    B32_VIDEO video;
    B32_FILESYSTEM filesystem;
    B32_CLOCK clock_service;
    B32_KEYBOARD keyboard;
    int ok;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("INKEY$ keyboard error", source, &codegen)) return;
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    init_fake_video(&video);
    vm_set_video(&vm, &video);
    b32_filesystem_init_stdio(&filesystem);
    vm_set_filesystem(&vm, &filesystem);
    init_fake_clock(&clock_service);
    vm_set_clock(&vm, &clock_service);
    state.status = -1;
    state.key = 0U;
    state.calls = 0UL;
    keyboard.context = &state;
    keyboard.poll_key = fake_keyboard_poll;
    vm_set_keyboard(&vm, &keyboard);
    ok = vm_run(&vm);
    if (ok || vm.error != VM_ERROR_KEYBOARD || state.calls != 1UL) {
        fail_test("INKEY$ keyboard error",
                  "keyboard backend error was not reported by the VM");
    }
    vm_destroy(&vm);
    codegen_destroy(&codegen);
}

static void test_inkey_returns_key_and_empty_string(void)
{
    static const char source[] =
        "K$ = INKEY$\n"
        "PRINT LEN(K$)\n"
        "PRINT K$\n"
        "END\n";
    static const char empty_source[] =
        "K$ = INKEY$()\n"
        "PRINT LEN(K$)\n"
        "PRINT K$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    TEST_KEYBOARD_STATE state;

    tests_run++;
    state.status = 1;
    state.key = 'Q';
    state.calls = 0UL;
    if (!execute_source_with_keyboard("INKEY$ returns key", source,
                                      &output, &vm, &codegen, &state)) return;
    if (strcmp(output.text, "1\nQ\n") != 0 || state.calls != 1UL) {
        fail_test("INKEY$ returns key", "key was not returned as a one-byte string");
    }
    cleanup_execution(&vm, &codegen);

    tests_run++;
    state.status = 0;
    state.key = 0U;
    state.calls = 0UL;
    if (!execute_source_with_keyboard("INKEY$ no key", empty_source,
                                      &output, &vm, &codegen, &state)) return;
    if (strcmp(output.text, "0\n\n") != 0 || state.calls != 1UL) {
        fail_test("INKEY$ no key", "no key did not return an empty string");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_escaped_string_quotes(void)
{
    static const char source[] =
        "PRINT \"A\"\"B\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("escaped string quotes", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "A\"B\n") != 0) {
        fail_test("escaped string quotes", "doubled quote was not decoded");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_multiplication_overflow(void)
{
    static const char source[] =
        "A = 50000 * 50000\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("multiplication overflow", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_INTEGER_OVERFLOW) {
        fail_test("multiplication overflow", "multiplication overflow was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_negative_power_error(void)
{
    static const char source[] =
        "A = 2 ^ -1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("negative exponent", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_NEGATIVE_EXPONENT) {
        fail_test("negative exponent", "negative integer exponent was not rejected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_minimum_integer_division(void)
{
    static const char source[] =
        "A = -2147483648 / 1\n"
        "PRINT A\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("minimum integer division", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "-2147483648\n") != 0) {
        fail_test("minimum integer division", "minimum INTEGER was mishandled by division");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_function_with_value_parameters(void)
{
    static const char source[] =
        "FUNCTION SOMA(A, B)\n"
        " SOMA = A + B\n"
        "END FUNCTION\n"
        "PRINT SOMA(10, 20)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("FUNCTION parameters", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "30\n") != 0) {
        fail_test("FUNCTION parameters", "function result or parameters were incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_recursive_factorial(void)
{
    static const char source[] =
        "FUNCTION FATORIAL(N)\n"
        " IF N <= 1 THEN\n"
        "  FATORIAL = 1\n"
        " ELSE\n"
        "  FATORIAL = N * FATORIAL(N - 1)\n"
        " END IF\n"
        "END FUNCTION\n"
        "PRINT FATORIAL(5)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("recursive factorial", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "120\n") != 0) {
        fail_test("recursive factorial", "recursive calls did not preserve frames");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_sub_parameter_passed_by_value(void)
{
    static const char source[] =
        "SUB INCREMENTA(VALOR)\n"
        " VALOR = VALOR + 1\n"
        "END SUB\n"
        "A = 10\n"
        "CALL INCREMENTA(A)\n"
        "PRINT A\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("SUB parameter by value", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "10\n") != 0) {
        fail_test("SUB parameter by value", "SUB changed caller variable");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_local_variables_are_isolated(void)
{
    static const char source[] =
        "FUNCTION ACUMULA(N)\n"
        " TOTAL = TOTAL + N\n"
        " ACUMULA = TOTAL\n"
        "END FUNCTION\n"
        "PRINT ACUMULA(5); ACUMULA(7)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("local variables isolated", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "57\n") != 0) {
        fail_test("local variables isolated", "local variable leaked between calls");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_nested_function_calls(void)
{
    static const char source[] =
        "FUNCTION DOBRA(N)\n"
        " DOBRA = N * 2\n"
        "END FUNCTION\n"
        "FUNCTION SOMA_DOIS(N)\n"
        " SOMA_DOIS = DOBRA(N) + DOBRA(N + 1)\n"
        "END FUNCTION\n"
        "PRINT SOMA_DOIS(10)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("nested function calls", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "42\n") != 0) {
        fail_test("nested function calls", "nested calls returned wrong value");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_gosub_inside_sub_returns_to_same_frame(void)
{
    static const char source[] =
        "SUB EXECUTA\n"
        " GOSUB 100\n"
        " PRINT \"SUB-END\"\n"
        " GOTO 200\n"
        "100: PRINT \"GOSUB\"\n"
        " RETURN\n"
        "200: REM END OF TEST SUB\n"
        "END SUB\n"
        "CALL EXECUTA\n"
        "PRINT \"MAIN-END\"\n"
        "END\n"
        ;
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("GOSUB inside SUB", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "GOSUB\nSUB-END\nMAIN-END\n") != 0) {
        fail_test("GOSUB inside SUB", "GOSUB returned to wrong call depth");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_string_function_and_parameter_copy(void)
{
    static const char source[] =
        "FUNCTION SAUDACAO$(NOME$)\n"
        " NOME$ = \"ALTERADO\"\n"
        " SAUDACAO$ = \"OLA \" + NOME$\n"
        "END FUNCTION\n"
        "NOME$ = \"ANA\"\n"
        "PRINT SAUDACAO$(NOME$)\n"
        "PRINT NOME$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("STRING function parameter copy", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "OLA ALTERADO\nANA\n") != 0) {
        fail_test("STRING function parameter copy",
                  "string parameter was not copied by value");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_recursive_calls_keep_loop_temporaries(void)
{
    static const char source[] =
        "FUNCTION REC(N)\n"
        " IF N <= 0 THEN\n"
        "  REC = 0\n"
        " ELSE\n"
        "  TOTAL = 0\n"
        "  FOR I = 1 TO N\n"
        "   TOTAL = TOTAL + REC(N - 1) + 1\n"
        "  NEXT I\n"
        "  REC = TOTAL\n"
        " END IF\n"
        "END FUNCTION\n"
        "PRINT REC(3)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("recursive local temporaries", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "15\n") != 0) {
        fail_test("recursive local temporaries",
                  "recursive calls overwrote FOR temporaries");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_call_stack_overflow_is_reported(void)
{
    static const char source[] =
        "FUNCTION SEMFIM(N)\n"
        " SEMFIM = SEMFIM(N + 1)\n"
        "END FUNCTION\n"
        "PRINT SEMFIM(0)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("call stack overflow", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_CALL_STACK_OVERFLOW) {
        fail_test("call stack overflow", "call-depth limit was not enforced");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_global_alias_inside_function(void)
{
    static const char source[] =
        "COUNT = 100\n"
        "FUNCTION INCREMENTA(N)\n"
        " GLOBAL COUNT\n"
        " COUNT = COUNT + N\n"
        " INCREMENTA = COUNT\n"
        "END FUNCTION\n"
        "PRINT INCREMENTA(2); INCREMENTA(3); COUNT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("GLOBAL alias in FUNCTION", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "102105105\n") != 0) {
        fail_test("GLOBAL alias in FUNCTION", "GLOBAL did not reference shared storage");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_explicit_return_from_function(void)
{
    static const char source[] =
        "FUNCTION ABSVAL(N)\n"
        " IF N < 0 THEN\n"
        "  ABSVAL = -N\n"
        " ELSE\n"
        "  ABSVAL = N\n"
        " END IF\n"
        " RETURN\n"
        "END FUNCTION\n"
        "PRINT ABSVAL(-25)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("explicit RETURN in FUNCTION", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "25\n") != 0) {
        fail_test("explicit RETURN in FUNCTION",
                  "RETURN did not return the function result variable");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_complete_sample_program(void)
{
    static const char source[] =
        "N = 5\n"
        "TOTAL = 0\n"
        "FOR I = 1 TO N\n"
        " TOTAL = TOTAL + I\n"
        "NEXT I\n"
        "IF TOTAL = 15 THEN\n"
        " PRINT \"SUM = \"; TOTAL\n"
        "ELSE\n"
        " PRINT \"UNEXPECTED RESULT\"\n"
        "END IF\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("complete VM sample", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "SUM = 15\n") != 0) {
        fail_test("complete VM sample", "complete BASIC program output was incorrect");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_integer_array_read_write(void)
{
    static const char source[] =
        "DIM VALUES(2) AS INTEGER\n"
        "VALUES(0) = 10\n"
        "VALUES(1) = 20\n"
        "VALUES(2) = 30\n"
        "PRINT VALUES(0); VALUES(1); VALUES(2)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("integer array read/write", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "102030\n") != 0) {
        fail_test("integer array read/write", "integer array values were incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_string_array_read_write(void)
{
    static const char source[] =
        "DIM NAMES$(1) AS STRING\n"
        "NAMES$(0) = \"ANA\"\n"
        "NAMES$(1) = \"BIA\"\n"
        "PRINT NAMES$(0); NAMES$(1)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("string array read/write", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "ANABIA\n") != 0) {
        fail_test("string array read/write", "string array values were incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_array_parameter_is_passed_by_reference(void)
{
    static const char source[] =
        "SUB CHANGE(V())\n"
        " V(1) = V(1) + 2\n"
        "END SUB\n"
        "DIM VALUES(2) AS INTEGER\n"
        "VALUES(1) = 40\n"
        "CALL CHANGE(VALUES)\n"
        "PRINT VALUES(1)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("array parameter by reference", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "42\n") != 0) {
        fail_test("array parameter by reference", "SUB did not modify caller array");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_string_array_parameter_is_passed_by_reference(void)
{
    static const char source[] =
        "SUB CHANGE(V$())\n"
        " V$(0) = \"CHANGED\"\n"
        "END SUB\n"
        "DIM NAMES$(0) AS STRING\n"
        "NAMES$(0) = \"ORIGINAL\"\n"
        "CALL CHANGE(NAMES$)\n"
        "PRINT NAMES$(0)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("string array parameter by reference", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "CHANGED\n") != 0) {
        fail_test("string array parameter by reference",
                  "SUB did not modify caller string array");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_local_arrays_are_isolated_during_recursion(void)
{
    static const char source[] =
        "FUNCTION SUM_ARRAYS(N)\n"
        " DIM TEMP(0) AS INTEGER\n"
        " TEMP(0) = N\n"
        " IF N <= 0 THEN\n"
        "  SUM_ARRAYS = TEMP(0)\n"
        " ELSE\n"
        "  SUM_ARRAYS = TEMP(0) + SUM_ARRAYS(N - 1)\n"
        " END IF\n"
        "END FUNCTION\n"
        "PRINT SUM_ARRAYS(4)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("local array recursion", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "10\n") != 0) {
        fail_test("local array recursion", "recursive local arrays were shared");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_array_upper_bound_error(void)
{
    static const char source[] =
        "DIM VALUES(1)\n"
        "VALUES(2) = 10\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("array upper bound", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_ARRAY_BOUNDS) {
        fail_test("array upper bound", "upper out-of-range index was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_array_negative_index_error(void)
{
    static const char source[] =
        "DIM VALUES(1)\n"
        "VALUES(-1) = 10\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("array negative index", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_ARRAY_BOUNDS) {
        fail_test("array negative index", "negative index was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_negative_array_bound_error(void)
{
    static const char source[] =
        "DIM VALUES(-1)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("negative array bound", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_INVALID_ARRAY_BOUND) {
        fail_test("negative array bound", "negative DIM upper bound was not rejected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_array_parameter_in_function(void)
{
    static const char source[] =
        "FUNCTION GET_TOTAL(V())\n"
        " GET_TOTAL = V(0) + V(1) + V(2)\n"
        "END FUNCTION\n"
        "DIM VALUES(2)\n"
        "VALUES(0) = 4\n"
        "VALUES(1) = 5\n"
        "VALUES(2) = 6\n"
        "PRINT GET_TOTAL(VALUES)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("array parameter in FUNCTION", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "15\n") != 0) {
        fail_test("array parameter in FUNCTION", "FUNCTION array parameter failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_global_array_alias_inside_sub(void)
{
    static const char source[] =
        "DIM VALUES(0)\n"
        "SUB CHANGE\n"
        " GLOBAL VALUES\n"
        " VALUES(0) = 77\n"
        "END SUB\n"
        "CALL CHANGE\n"
        "PRINT VALUES(0)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("GLOBAL array alias", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "77\n") != 0) {
        fail_test("GLOBAL array alias", "GLOBAL alias did not point to array storage");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_array_read_out_of_bounds(void)
{
    static const char source[] =
        "DIM VALUES(1)\n"
        "PRINT VALUES(2)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("array read out of bounds", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    if (vm_run(&vm) || vm.error != VM_ERROR_ARRAY_BOUNDS) {
        fail_test("array read out of bounds", "out-of-range read was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_nested_array_reference_calls(void)
{
    static const char source[] =
        "SUB INNER(W())\n"
        " W(0) = W(0) + 5\n"
        "END SUB\n"
        "SUB OUTER(V())\n"
        " CALL INNER(V)\n"
        "END SUB\n"
        "DIM VALUES(0)\n"
        "VALUES(0) = 10\n"
        "CALL OUTER(VALUES)\n"
        "PRINT VALUES(0)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("nested array-reference calls", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "15\n") != 0) {
        fail_test("nested array-reference calls",
                  "nested procedures did not preserve array reference");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_arrays_example_program(void)
{
    static const char source[] =
        "DIM VALUES(3) AS INTEGER\n"
        "DIM NAMES$(2) AS STRING\n"
        "VALUES(0) = 10\n"
        "VALUES(1) = 20\n"
        "VALUES(2) = 30\n"
        "VALUES(3) = 40\n"
        "NAMES$(0) = \"ANA\"\n"
        "NAMES$(1) = \"BIA\"\n"
        "NAMES$(2) = \"CAIO\"\n"
        "SUB ADD_TO_FIRST(ITEMS())\n"
        " ITEMS(0) = ITEMS(0) + 5\n"
        "END SUB\n"
        "CALL ADD_TO_FIRST(VALUES)\n"
        "PRINT \"VALUES: \"; VALUES(0); \", \"; VALUES(1); \", \"; VALUES(2); \", \"; VALUES(3)\n"
        "PRINT \"NAMES: \"; NAMES$(0); \", \"; NAMES$(1); \", \"; NAMES$(2)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("arrays example program", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text,
        "VALUES: 15, 20, 30, 40\nNAMES: ANA, BIA, CAIO\n") != 0) {
        fail_test("arrays example program", "example output did not match");
    }
    cleanup_execution(&vm, &codegen);
}

static int run_expected_vm_error(const char *name, const char *source,
                                 const char *input, B32_VM_ERROR expected)
{
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    B32_FILESYSTEM filesystem;
    int run_result;
    int matched;

    memset(&output, 0, sizeof(output));
    set_fake_input(input);
    if (!build_bytecode(name, source, &codegen)) {
        return 0;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    b32_filesystem_init_stdio(&filesystem);
    vm_set_filesystem(&vm, &filesystem);
    run_result = vm_run(&vm);
    matched = (!run_result && vm.error == expected);
    if (!matched) {
        printf("  expected VM error: %s; received: %s\n",
               vm_error_string(expected), vm_error_string(vm.error));
        fail_test(name, "VM did not report the expected input error");
    }
    cleanup_execution(&vm, &codegen);
    return matched;
}

static void test_input_double_value(void)
{
    static const char source[] =
        "DIM AMOUNT AS DOUBLE\n"
        "INPUT AMOUNT\n"
        "PRINT AMOUNT\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("3.125\n");
    if (!execute_source("INPUT DOUBLE", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? 3.125\n") != 0) {
        fail_test("INPUT DOUBLE", "decimal input was not parsed correctly");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_double_function_and_parameter_promotion(void)
{
    static const char source[] =
        "FUNCTION ADD_HALF(VALUE AS DOUBLE) AS DOUBLE\n"
        "  ADD_HALF = VALUE + 0.5\n"
        "END FUNCTION\n"
        "PRINT ADD_HALF(2)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("DOUBLE function parameter promotion", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "2.5\n") != 0) {
        fail_test("DOUBLE function parameter promotion",
                  "integer argument was not promoted to DOUBLE");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_double_array_element(void)
{
    static const char source[] =
        "DIM VALUES(2) AS DOUBLE\n"
        "INPUT VALUES(1)\n"
        "PRINT VALUES(1)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("4.25\n");
    if (!execute_source("INPUT DOUBLE array element", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? 4.25\n") != 0) {
        fail_test("INPUT DOUBLE array element", "decimal array input failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_prompt_and_integer(void)
{
    static const char source[] =
        "INPUT \"Age: \"; AGE\n"
        "PRINT AGE\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("42\n");
    if (!execute_source("INPUT prompt and integer", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "Age: 42\n") != 0) {
        printf("  actual output: [%s]\n", output.text);
        fail_test("INPUT prompt and integer", "prompt or integer was incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_multiple_values_and_quoted_comma(void)
{
    static const char source[] =
        "INPUT A, B, NAME$\n"
        "PRINT A; \",\"; B; \",\"; NAME$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("10, 20, \"DOE, JANE\"\r\n");
    if (!execute_source("INPUT multiple fields", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? 10,20,DOE, JANE\n") != 0) {
        fail_test("INPUT multiple fields", "comma-separated fields were not parsed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_escaped_quotes(void)
{
    static const char source[] =
        "INPUT TEXT$\n"
        "PRINT TEXT$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("\"HELLO \"\"WORLD\"\"\"\n");
    if (!execute_source("INPUT escaped quotes", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? HELLO \"WORLD\"\n") != 0) {
        fail_test("INPUT escaped quotes", "doubled quotes were not decoded");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_line_input_preserves_entire_line(void)
{
    static const char source[] =
        "LINE INPUT \"Text: \"; TEXT$\n"
        "PRINT TEXT$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("  first, second \"quoted\"\" text  \n");
    if (!execute_source("LINE INPUT full line", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text,
               "Text:   first, second \"quoted\"\" text  \n") != 0) {
        printf("  actual output: [%s]\n", output.text);
        fail_test("LINE INPUT full line", "LINE INPUT changed line contents");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_repeated_lines_and_crlf(void)
{
    static const char source[] =
        "INPUT A\n"
        "INPUT B\n"
        "PRINT A; \",\"; B\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("7\r\n8\n");
    if (!execute_source("INPUT CRLF", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? ? 7,8\n") != 0) {
        fail_test("INPUT CRLF", "CRLF normalization or repeated INPUT failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_array_element(void)
{
    static const char source[] =
        "DIM VALUES(2) AS INTEGER\n"
        "INPUT VALUES(1)\n"
        "PRINT VALUES(1)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("99\n");
    if (!execute_source("INPUT array element", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? 99\n") != 0) {
        fail_test("INPUT array element", "array element was not assigned");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_minimum_integer(void)
{
    static const char source[] =
        "INPUT VALUE\n"
        "PRINT VALUE\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("-2147483648\n");
    if (!execute_source("INPUT minimum integer", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? -2147483648\n") != 0) {
        fail_test("INPUT minimum integer", "minimum signed 32-bit value was rejected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_line_input_dynamic_length(void)
{
    static const char source[] =
        "LINE INPUT TEXT$\n"
        "PRINT TEXT$\n"
        "END\n";
    char input[192];
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    unsigned long i;

    tests_run++;
    for (i = 0UL; i < 150UL; i++) {
        input[i] = 'Z';
    }
    input[150] = '\n';
    input[151] = '\0';
    set_fake_input(input);
    if (!execute_source("LINE INPUT dynamic length", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (output.length != 151UL) {
        fail_test("LINE INPUT dynamic length", "long input was truncated");
    } else {
        for (i = 0UL; i < 150UL; i++) {
            if (output.text[i] != 'Z') {
                fail_test("LINE INPUT dynamic length", "long input content changed");
                break;
            }
        }
        if (output.text[150] != '\n') {
            fail_test("LINE INPUT dynamic length", "output newline was missing");
        }
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_unavailable_console(void)
{
    static const char source[] = "INPUT VALUE\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int run_result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("INPUT unavailable console", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = (B32_CONSOLE_READ_CHAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    run_result = vm_run(&vm);
    if (run_result || vm.error != VM_ERROR_INPUT_UNAVAILABLE) {
        fail_test("INPUT unavailable console", "missing input backend was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_empty_quoted_string(void)
{
    static const char source[] =
        "INPUT TEXT$\n"
        "PRINT TEXT$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    set_fake_input("\"\"\n");
    if (!execute_source("INPUT empty quoted string", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "? \n") != 0) {
        fail_test("INPUT empty quoted string", "empty quoted string was not accepted");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_backend_error(void)
{
    static const char source[] = "INPUT VALUE\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int run_result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("INPUT backend error", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    fake_input_error = 1;
    vm_init(&vm, &codegen.bytecode, &console);
    run_result = vm_run(&vm);
    fake_input_error = 0;
    if (run_result || vm.error != VM_ERROR_CONSOLE) {
        fail_test("INPUT backend error", "backend read error was not propagated");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_input_invalid_double_is_error(void)
{
    static const char source[] =
        "DIM VALUE AS DOUBLE\n"
        "INPUT VALUE\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("INPUT invalid DOUBLE", source,
                                "12.5oops\n", VM_ERROR_INPUT_FORMAT);
}

static void test_input_invalid_integer_is_error(void)
{
    static const char source[] = "INPUT VALUE\nEND\n";

    tests_run++;
    (void)run_expected_vm_error("INPUT invalid integer", source,
                                "12X\n", VM_ERROR_INPUT_FORMAT);
}

static void test_input_out_of_range_integer_is_error(void)
{
    static const char source[] = "INPUT VALUE\nEND\n";

    tests_run++;
    (void)run_expected_vm_error("INPUT integer range", source,
                                "2147483648\n", VM_ERROR_INPUT_FORMAT);
}

static void test_input_eof_is_reported(void)
{
    static const char source[] = "INPUT VALUE\nEND\n";

    tests_run++;
    (void)run_expected_vm_error("INPUT EOF", source, "",
                                VM_ERROR_INPUT_EOF);
}

static void test_video_commands_and_dimensions(void)
{
    static const char source[] =
        "CLS\n"
        "LOCATE 5, 12\n"
        "COLOR 14, 1\n"
        "PRINT SCREENWIDTH()\n"
        "PRINT SCREENHEIGHT()\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("video commands and dimensions", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "100\n30\n") != 0 ||
        fake_video_state.clear_count != 1UL ||
        fake_video_state.locate_count != 1UL ||
        fake_video_state.last_row != 5UL ||
        fake_video_state.last_column != 12UL ||
        fake_video_state.color_count != 1UL ||
        fake_video_state.foreground != 14 ||
        fake_video_state.background != 1) {
        fail_test("video commands and dimensions",
                  "video callbacks or dimension values were incorrect");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_invalid_color_is_reported(void)
{
    static const char source[] = "COLOR 16, 0\nEND\n";
    tests_run++;
    (void)run_expected_vm_error("invalid video color", source, "",
                                VM_ERROR_INVALID_VIDEO_PARAMETER);
}

static void test_invalid_locate_is_reported(void)
{
    static const char source[] = "LOCATE 0, 1\nEND\n";
    tests_run++;
    (void)run_expected_vm_error("invalid video coordinate", source, "",
                                VM_ERROR_INVALID_VIDEO_PARAMETER);
}

static void test_missing_video_backend_is_reported(void)
{
    static const char source[] = "CLS\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int run_result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode("missing video backend", source, &codegen)) {
        return;
    }
    vm_init(&vm, &codegen.bytecode, &console);
    run_result = vm_run(&vm);
    if (run_result || vm.error != VM_ERROR_VIDEO) {
        fail_test("missing video backend", "missing video backend was not detected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_video_backend_failure_is_reported(void)
{
    static const char source[] = "CLS\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    B32_VIDEO video;
    int run_result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode("video backend failure", source, &codegen)) {
        return;
    }
    init_fake_video(&video);
    video.clear = (B32_VIDEO_CLEAR_FN)0;
    vm_init(&vm, &codegen.bytecode, &console);
    vm_set_video(&vm, &video);
    run_result = vm_run(&vm);
    if (run_result || vm.error != VM_ERROR_VIDEO) {
        fail_test("video backend failure", "backend failure was not propagated");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_file_print_line_input_eof(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_text.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"VALUE=\"; 123\n"
        "PRINT #1, \"SECOND\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_text.txt\" FOR INPUT AS #1\n"
        "LINE INPUT #1, FIRST$\n"
        "LINE INPUT #1, SECOND$\n"
        "PRINT FIRST$\n"
        "PRINT SECOND$\n"
        "PRINT EOF(1)\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("file PRINT LINE INPUT EOF", source, &output,
                        &vm, &codegen)) {
        remove("build/b32_vm_text.txt");
        return;
    }
    if (strcmp(output.text, "VALUE=123\nSECOND\n-1\n") != 0) {
        fail_test("file PRINT LINE INPUT EOF", "file text round trip mismatch");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_text.txt");
}

static void test_file_input_multiple_fields(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_fields.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"10,20,\"; \"HELLO WORLD\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_fields.txt\" FOR INPUT AS #1\n"
        "INPUT #1, A, B, NAME$\n"
        "PRINT A; \":\"; B; \":\"; NAME$\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("file INPUT multiple fields", source, &output,
                        &vm, &codegen)) {
        remove("build/b32_vm_fields.txt");
        return;
    }
    if (strcmp(output.text, "10:20:HELLO WORLD\n") != 0) {
        fail_test("file INPUT multiple fields", "comma-separated fields mismatch");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_fields.txt");
}

static void test_file_eof_loop(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_eof.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"ONE\"\n"
        "PRINT #1, \"TWO\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_eof.txt\" FOR INPUT AS #1\n"
        "WHILE NOT EOF(1)\n"
        " LINE INPUT #1, LINE$\n"
        " PRINT LINE$\n"
        "WEND\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("EOF loop with file", source, &output, &vm,
                        &codegen)) {
        remove("build/b32_vm_eof.txt");
        return;
    }
    if (strcmp(output.text, "ONE\nTWO\n") != 0) {
        fail_test("EOF loop with file", "EOF loop did not read all lines");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_eof.txt");
}

static void test_binary_get_put_integer_and_string(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_binary.dat\" FOR BINARY AS #1\n"
        "PUT #1, 1, -123456789\n"
        "PUT #1, 5, \"ABC\"\n"
        "PRINT EOF(1)\n"
        "GET #1, 1, VALUE\n"
        "GET #1, 5, TEXT$\n"
        "PRINT VALUE\n"
        "PRINT TEXT$\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    FILE *file;
    unsigned char bytes[11];
    size_t count;

    tests_run++;
    if (!execute_source("binary GET PUT", source, &output, &vm, &codegen)) {
        remove("build/b32_vm_binary.dat");
        return;
    }
    if (strcmp(output.text, "-1\n-123456789\nABC\n") != 0) {
        fail_test("binary GET PUT", "binary integer/string round trip mismatch");
    }
    cleanup_execution(&vm, &codegen);
    file = fopen("build/b32_vm_binary.dat", "rb");
    if (file == (FILE *)0) {
        fail_test("binary GET PUT", "could not inspect binary representation");
    } else {
        memset(bytes, 0, sizeof(bytes));
        count = fread(bytes, 1U, sizeof(bytes), file);
        (void)fclose(file);
        if (count != 11U || bytes[0] != 0xEBU || bytes[1] != 0x32U ||
            bytes[2] != 0xA4U || bytes[3] != 0xF8U ||
            bytes[4] != 3U || bytes[5] != 0U || bytes[6] != 0U ||
            bytes[7] != 0U || bytes[8] != 'A' || bytes[9] != 'B' ||
            bytes[10] != 'C') {
            fail_test("binary GET PUT", "on-disk data is not specified little-endian format");
        }
    }
    remove("build/b32_vm_binary.dat");
}

static void test_binary_string_with_zero_length(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_empty.bin\" FOR BINARY AS #1\n"
        "PUT #1, 1, \"\"\n"
        "GET #1, 1, EMPTY$\n"
        "IF EMPTY$ = \"\" THEN PRINT \"EMPTY\"\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("binary empty string", source, &output, &vm,
                        &codegen)) {
        remove("build/b32_vm_empty.bin");
        return;
    }
    if (strcmp(output.text, "EMPTY\n") != 0) {
        fail_test("binary empty string", "zero-length string did not round trip");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_empty.bin");
}

static void test_file_read_after_eof_reports_error(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_eof_error.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"X\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_eof_error.txt\" FOR INPUT AS #1\n"
        "LINE INPUT #1, TEXT$\n"
        "LINE INPUT #1, TEXT$\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("file read past EOF", source, "",
                                VM_ERROR_FILE_EOF);
    remove("build/b32_vm_eof_error.txt");
}

static void test_file_eof_with_crlf(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_crlf.txt\" FOR INPUT AS #1\n"
        "WHILE NOT EOF(1)\n"
        " LINE INPUT #1, LINE$\n"
        " PRINT LINE$\n"
        "WEND\n"
        "CLOSE #1\n"
        "END\n";
    FILE *file;
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    file = fopen("build/b32_vm_crlf.txt", "wb");
    if (file == (FILE *)0) {
        fail_test("file EOF with CRLF", "could not create CRLF fixture");
        return;
    }
    (void)fwrite("FIRST\r\nSECOND\r\n", 1U, 15U, file);
    (void)fclose(file);
    if (!execute_source("file EOF with CRLF", source, &output, &vm,
                        &codegen)) {
        remove("build/b32_vm_crlf.txt");
        return;
    }
    if (strcmp(output.text, "FIRST\nSECOND\n") != 0) {
        fail_test("file EOF with CRLF", "CRLF EOF loop skipped or duplicated a line");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_crlf.txt");
}

static void test_file_append_mode(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_append.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"ONE\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_append.txt\" FOR APPEND AS #1\n"
        "PRINT #1, \"TWO\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_append.txt\" FOR INPUT AS #1\n"
        "LINE INPUT #1, A$\n"
        "LINE INPUT #1, B$\n"
        "PRINT A$; \":\"; B$\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("file APPEND mode", source, &output, &vm, &codegen)) {
        remove("build/b32_vm_append.txt");
        return;
    }
    if (strcmp(output.text, "ONE:TWO\n") != 0) {
        fail_test("file APPEND mode", "APPEND did not preserve existing data");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_append.txt");
}

static void test_close_all_file_channels(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_close1.txt\" FOR OUTPUT AS #1\n"
        "OPEN \"build/b32_vm_close2.txt\" FOR OUTPUT AS #2\n"
        "PRINT #1, \"A\"\n"
        "PRINT #2, \"B\"\n"
        "CLOSE\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("CLOSE all channels", source, &output, &vm,
                        &codegen)) {
        remove("build/b32_vm_close1.txt");
        remove("build/b32_vm_close2.txt");
        return;
    }
    if (vm.file_channels[0].is_open || vm.file_channels[1].is_open) {
        fail_test("CLOSE all channels", "CLOSE without channel left handles open");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_close1.txt");
    remove("build/b32_vm_close2.txt");
}

static void test_file_input_into_array_elements(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_array_input.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"7,8\"\n"
        "CLOSE #1\n"
        "OPEN \"build/b32_vm_array_input.txt\" FOR INPUT AS #1\n"
        "DIM VALUES(1)\n"
        "INPUT #1, VALUES(0), VALUES(1)\n"
        "PRINT VALUES(0); \":\"; VALUES(1)\n"
        "CLOSE #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("file INPUT array elements", source, &output,
                        &vm, &codegen)) {
        remove("build/b32_vm_array_input.txt");
        return;
    }
    if (strcmp(output.text, "7:8\n") != 0) {
        fail_test("file INPUT array elements", "file input did not store array values");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_vm_array_input.txt");
}

static void test_vm_destroy_closes_open_files(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_autoclose.txt\" FOR OUTPUT AS #1\n"
        "PRINT #1, \"FLUSHED\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    FILE *file;
    char buffer[32];
    size_t count;

    tests_run++;
    if (!execute_source("VM destroy closes files", source, &output,
                        &vm, &codegen)) {
        remove("build/b32_vm_autoclose.txt");
        return;
    }
    if (!vm.file_channels[0].is_open) {
        fail_test("VM destroy closes files", "test did not leave file open");
    }
    cleanup_execution(&vm, &codegen);
    file = fopen("build/b32_vm_autoclose.txt", "r");
    if (file == (FILE *)0) {
        fail_test("VM destroy closes files", "file was not closed/flushed");
        remove("build/b32_vm_autoclose.txt");
        return;
    }
    memset(buffer, 0, sizeof(buffer));
    count = fread(buffer, 1U, sizeof(buffer) - 1U, file);
    (void)fclose(file);
    if (count != 8U || strcmp(buffer, "FLUSHED\n") != 0) {
        fail_test("VM destroy closes files", "automatic close did not flush data");
    }
    remove("build/b32_vm_autoclose.txt");
}

static void test_get_rejects_zero_position(void)
{
    static const char source[] =
        "OPEN \"build/b32_vm_badpos.bin\" FOR BINARY AS #1\n"
        "GET #1, 0, VALUE\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("binary GET zero position", source, "",
                                VM_ERROR_INVALID_FILE_POSITION);
    remove("build/b32_vm_badpos.bin");
}

static void test_file_operation_on_unopened_channel(void)
{
    static const char source[] =
        "PRINT #2, \"NO FILE\"\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("PRINT unopened channel", source, "",
                                VM_ERROR_FILE_CHANNEL);
}

static void test_on_error_resume_next(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = 10 / 0\n"
        "PRINT \"AFTER\"\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("ON ERROR RESUME NEXT", source, &output,
                        &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "5\ndivision by zero\nAFTER\n") != 0) {
        fail_test("ON ERROR RESUME NEXT", "error values or next-statement resume mismatch");
    }
    if (vm.last_error != VM_ERROR_DIVISION_BY_ZERO) {
        fail_test("ON ERROR RESUME NEXT", "last error code was not preserved");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_error_string_temporary_is_initialized(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = 1 / 0\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR$\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("ERR$ temporary is initialized", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text,
               "division by zero\ndivision by zero\n") != 0) {
        fail_test("ERR$ temporary is initialized",
                  "repeated ERR$ loads did not produce stable strings");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_resume_retries_whole_statement(void)
{
    static const char source[] =
        "N = 0\n"
        "ON ERROR GOTO HANDLER\n"
        "A = 10 / N\n"
        "PRINT A\n"
        "END\n"
        "HANDLER:\n"
        "N = 2\n"
        "RESUME\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RESUME retries complete statement", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "5\n") != 0) {
        fail_test("RESUME retries complete statement", "statement was not reevaluated after handler correction");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_resume_to_label(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = 1 / 0\n"
        "PRINT \"SHOULD NOT PRINT\"\n"
        "END\n"
        "HANDLER:\n"
        "RESUME FINISH\n"
        "FINISH:\n"
        "PRINT \"DONE\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RESUME to label", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "DONE\n") != 0) {
        fail_test("RESUME to label", "RESUME label target was not followed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_error_handler_catches_function_error(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "X = FAIL()\n"
        "PRINT X\n"
        "END\n"
        "FUNCTION FAIL()\n"
        "A = 10 / 0\n"
        "FAIL = 7\n"
        "END FUNCTION\n"
        "HANDLER:\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("error handler catches FUNCTION error", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "division by zero\n7\n") != 0) {
        fail_test("error handler catches FUNCTION error", "suspended function frame was not restored correctly");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_error_handler_is_not_recursive(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = 1 / 0\n"
        "END\n"
        "HANDLER:\n"
        "B = 1 / 0\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("handler recursion guard", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    result = vm_run(&vm);
    if (result || vm.error != VM_ERROR_DIVISION_BY_ZERO) {
        fail_test("handler recursion guard", "an error inside the handler was incorrectly handled recursively");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_on_error_goto_zero_disables_handler(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "ON ERROR GOTO 0\n"
        "A = 1 / 0\n"
        "END\n"
        "HANDLER:\n"
        "PRINT \"SHOULD NOT PRINT\"\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("ON ERROR GOTO 0", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    result = vm_run(&vm);
    if (result || vm.error != VM_ERROR_DIVISION_BY_ZERO ||
        output.length != 0UL) {
        fail_test("ON ERROR GOTO 0", "disabled handler still caught the runtime error");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_error_handler_scoped_to_sub(void)
{
    static const char source[] =
        "CALL WORK\n"
        "PRINT \"MAIN CONTINUES\"\n"
        "END\n"
        "SUB WORK\n"
        "ON ERROR GOTO LOCAL_HANDLER\n"
        "A = 1 / 0\n"
        "PRINT \"SUB CONTINUES\"\n"
        "RETURN\n"
        "LOCAL_HANDLER:\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n"
        "END SUB\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("error handler scoped to SUB", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text,
               "division by zero\nSUB CONTINUES\nMAIN CONTINUES\n") != 0) {
        fail_test("error handler scoped to SUB", "procedure-local handler or caller handler restoration failed");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_error_handler_catches_filesystem_failure(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "OPEN \"build/b32_missing_error_test.txt\" FOR INPUT AS #1\n"
        "PRINT \"CONTINUED\"\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    remove("build/b32_missing_error_test.txt");
    if (!execute_source("error handler catches filesystem failure", source,
                        &output, &vm, &codegen)) {
        remove("build/b32_missing_error_test.txt");
        return;
    }
    if (strcmp(output.text, "filesystem operation failed\nCONTINUED\n") != 0) {
        fail_test("error handler catches filesystem failure", "filesystem error was not exposed or resumed correctly");
    }
    cleanup_execution(&vm, &codegen);
    remove("build/b32_missing_error_test.txt");
}

static void test_error_in_loop_condition_uses_loop_statement_context(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "DO\n"
        "PRINT \"BODY\"\n"
        "LOOP UNTIL 1 / 0\n"
        "PRINT \"AFTER\"\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("error in DO condition keeps parent statement", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text,
               "BODY\ndivision by zero\nAFTER\n") != 0) {
        fail_test("error in DO condition keeps parent statement",
                  "RESUME NEXT did not skip the complete DO statement");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_resume_without_active_error(void)
{
    static const char source[] = "RESUME\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("RESUME without error", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    result = vm_run(&vm);
    if (result || vm.error != VM_ERROR_RESUME_WITHOUT_ERROR) {
        fail_test("RESUME without error", "RESUME without active error was not rejected");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_open_without_filesystem_backend(void)
{
    static const char source[] =
        "OPEN \"no_backend.txt\" FOR INPUT AS #1\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    B32_CONSOLE console;
    int result;

    tests_run++;
    memset(&output, 0, sizeof(output));
    if (!build_bytecode("OPEN without filesystem", source, &codegen)) {
        return;
    }
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    vm_init(&vm, &codegen.bytecode, &console);
    result = vm_run(&vm);
    if (result || vm.error != VM_ERROR_FILESYSTEM) {
        fail_test("OPEN without filesystem", "missing filesystem backend not reported");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_string_intrinsics(void)
{
    static const char source[] =
        "S$ = \"BASIC-32\"\n"
        "PRINT LEN(S$)\n"
        "PRINT LEFT$(S$, 5)\n"
        "PRINT RIGHT$(S$, 2)\n"
        "PRINT MID$(S$, 2, 3)\n"
        "PRINT INSTR(S$, \"32\")\n"
        "PRINT INSTR(3, S$, \"IC\")\n"
        "PRINT CHR$(65)\n"
        "PRINT ASC(\"Z\")\n"
        "PRINT STR$(-2147483648)\n"
        "PRINT VAL(\" -123 \")\n"
        "PRINT \"[\"; SPACE$(3); \"]\"\n"
        "PRINT STRING$(4, \"x\")\n"
        "PRINT STRING$(3, 65)\n"
        "PRINT ASC(CHR$(255))\n"
        "PRINT LEN(CHR$(0))\n"
        "PRINT ASC(STRING$(1, 0))\n"
        "END\n";
    static const char expected[] =
        "8\nBASIC\n32\nASI\n7\n4\nA\n90\n-2147483648\n-123\n[   ]\nxxxx\nAAA\n255\n1\n0\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("string intrinsics", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, expected) != 0) {
        printf("  expected: %s", expected);
        printf("  received: %s", output.text);
        fail_test("string intrinsics", "unexpected output");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_string_intrinsic_edge_cases(void)
{
    static const char source[] =
        "PRINT LEFT$(\"ABC\", 99)\n"
        "PRINT RIGHT$(\"ABC\", 0)\n"
        "PRINT MID$(\"ABC\", 2)\n"
        "PRINT MID$(\"ABC\", 99, 2)\n"
        "PRINT INSTR(\"ABC\", \"\")\n"
        "PRINT INSTR(4, \"ABC\", \"A\")\n"
        "PRINT STRING$(0, \"x\")\n"
        "END\n";
    static const char expected[] = "ABC\n\nBC\n\n1\n0\n\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("string intrinsic edge cases", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, expected) != 0) {
        fail_test("string intrinsic edge cases", "unexpected output");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_integer_intrinsics(void)
{
    static const char source[] =
        "PRINT ABS(-9)\n"
        "PRINT SGN(-5)\n"
        "PRINT SGN(0)\n"
        "PRINT SGN(5)\n"
        "PRINT MIN(2, 8)\n"
        "PRINT MAX(2, 8)\n"
        "PRINT SQR(80)\n"
        "PRINT SQR(2147395600)\n"
        "END\n";
    static const char expected[] = "9\n-1\n0\n1\n2\n8\n8\n46340\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("integer intrinsics", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, expected) != 0) {
        fail_test("integer intrinsics", "unexpected output");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_rnd_intrinsic(void)
{
    static const char source[] =
        "A = RND(10)\n"
        "B = RND()\n"
        "PRINT A >= 0 AND A < 10\n"
        "PRINT B >= 0 AND B <= 2147483647\n"
        "END\n";
    static const char expected[] = "-1\n-1\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RND intrinsic", source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, expected) != 0) {
        fail_test("RND intrinsic", "random integer was outside requested range");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_intrinsic_runtime_errors(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = VAL(\"NOT A NUMBER\")\n"
        "PRINT \"AFTER VAL\"\n"
        "B$ = LEFT$(\"ABC\", -1)\n"
        "PRINT \"AFTER LEFT\"\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("intrinsic runtime errors", source,
                        &output, &vm, &codegen)) {
        return;
    }
    /* Check both handler diagnostics and continuation after each failure. */
    if (strstr(output.text, "AFTER VAL\n") == (char *)0 ||
        strstr(output.text, "AFTER LEFT\n") == (char *)0 ||
        strstr(output.text, "string does not contain a valid 32-bit integer") ==
            (char *)0 ||
        strstr(output.text, "invalid intrinsic function argument") ==
            (char *)0) {
        fail_test("intrinsic runtime errors", "handler did not report and resume errors");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_intrinsic_overflow_and_invalid_values(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "A = ABS(-2147483648)\n"
        "PRINT \"AFTER ABS\"\n"
        "B = SQR(-1)\n"
        "PRINT \"AFTER SQR\"\n"
        "END\n"
        "HANDLER:\n"
        "PRINT ERR$\n"
        "RESUME NEXT\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("intrinsic overflow and invalid values", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strstr(output.text, "32-bit integer overflow") == (char *)0 ||
        strstr(output.text, "invalid intrinsic function argument") == (char *)0 ||
        strstr(output.text, "AFTER ABS\n") == (char *)0 ||
        strstr(output.text, "AFTER SQR\n") == (char *)0) {
        fail_test("intrinsic overflow and invalid values", "expected errors were not handled");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_data_read_integer_and_string_items(void)
{
    static const char source[] =
        "DATA 10, -20, \"THREE\", \"\"\n"
        "READ A, B, C$, D$\n"
        "PRINT A\n"
        "PRINT B\n"
        "PRINT C$\n"
        "PRINT LEN(D$)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("DATA READ integer and string", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "10\n-20\nTHREE\n0\n") != 0 ||
        codegen.bytecode.data_count != 4UL) {
        fail_test("DATA READ integer and string",
                  "DATA values were not read in source order");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_restore_default_rewinds_data(void)
{
    static const char source[] =
        "DATA 5, 6\n"
        "READ A\n"
        "RESTORE\n"
        "READ B\n"
        "PRINT A; \" \"; B\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RESTORE default", source, &output, &vm,
                        &codegen)) {
        return;
    }
    if (strcmp(output.text, "5 5\n") != 0) {
        fail_test("RESTORE default", "RESTORE did not reset DATA cursor to zero");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_restore_label_selects_data_position(void)
{
    static const char source[] =
        "DATA 1, 2\n"
        "SECOND:\n"
        "DATA 10, 20\n"
        "READ A\n"
        "RESTORE SECOND\n"
        "READ B, C\n"
        "PRINT A; \",\"; B; \",\"; C\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;
    unsigned long i;
    int found_restore;

    tests_run++;
    if (!execute_source("RESTORE label", source, &output, &vm,
                        &codegen)) {
        return;
    }
    found_restore = 0;
    for (i = 0UL; i < codegen.bytecode.instruction_count; i++) {
        if (codegen.bytecode.instructions[i].opcode == BC_RESTORE_DATA &&
            codegen.bytecode.instructions[i].operand == 2UL) {
            found_restore = 1;
        }
    }
    if (strcmp(output.text, "1,10,20\n") != 0 || !found_restore) {
        fail_test("RESTORE label", "RESTORE label did not select the matching DATA position");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_data_items_in_procedure_source_order(void)
{
    static const char source[] =
        "DATA 1\n"
        "SUB ADD_DATA\n"
        " DATA 2\n"
        "END SUB\n"
        "DATA 3\n"
        "READ A, B, C\n"
        "PRINT A; B; C\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("DATA in procedure source order", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "123\n") != 0 ||
        codegen.bytecode.data_count != 3UL) {
        fail_test("DATA in procedure source order",
                  "DATA pool did not preserve lexical source order across procedures");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_data_inside_procedure_restore_label(void)
{
    static const char source[] =
        "DATA 1\n"
        "SUB WORK\n"
        "HERE:\n"
        " DATA 10, 20\n"
        " RESTORE HERE\n"
        " READ A\n"
        " PRINT A\n"
        "END SUB\n"
        "CALL WORK\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RESTORE label in procedure", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "10\n") != 0) {
        fail_test("RESTORE label in procedure",
                  "procedure-scoped RESTORE label resolved incorrectly");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_read_out_of_data_error(void)
{
    static const char source[] =
        "DATA 1\n"
        "READ A, B\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("READ past DATA end", source, "",
                                VM_ERROR_OUT_OF_DATA);
}

static void test_read_data_type_mismatch_error(void)
{
    static const char source[] =
        "DATA 123\n"
        "READ NAME$\n"
        "END\n";

    tests_run++;
    (void)run_expected_vm_error("READ DATA type mismatch", source, "",
                                VM_ERROR_DATA_TYPE);
}

static void test_restore_numeric_label_selects_data_position(void)
{
    static const char source[] =
        "10 DATA 1, 2\n"
        "READ A\n"
        "RESTORE 10\n"
        "READ B\n"
        "PRINT A; \",\"; B\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RESTORE numeric label", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "1,1\n") != 0) {
        fail_test("RESTORE numeric label",
                  "numeric RESTORE label did not rewind to its DATA position");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_read_into_explicit_string_type(void)
{
    static const char source[] =
        "DIM NAME AS STRING\n"
        "DATA \"BASIC-32\"\n"
        "READ NAME\n"
        "PRINT NAME\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("READ explicit AS STRING", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "BASIC-32\n") != 0) {
        fail_test("READ explicit AS STRING",
                  "READ did not use the declared STRING type without a $ suffix");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_data_string_with_doubled_quotes(void)
{
    static const char source[] =
        "DATA \"A\"\"B\"\n"
        "READ TEXT$\n"
        "PRINT TEXT$\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("DATA doubled quote string", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "A\"B\n") != 0) {
        fail_test("DATA doubled quote string",
                  "DATA string did not decode doubled quotes");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_read_into_array_elements(void)
{
    static const char source[] =
        "DIM VALUES(2) AS INTEGER\n"
        "DATA 7, 8, 9\n"
        "READ VALUES(0), VALUES(1), VALUES(2)\n"
        "PRINT VALUES(0); VALUES(1); VALUES(2)\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("READ into array elements", source,
                        &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, "789\n") != 0) {
        fail_test("READ into array elements", "READ did not store array elements");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_on_goto_selects_one_based_target(void)
{
    static const char source[] =
        "ON 2 GOTO FIRST, SECOND\n"
        "PRINT \"FALLTHROUGH\"\n"
        "END\n"
        "FIRST:\n"
        "PRINT \"FIRST\"\n"
        "END\n"
        "SECOND:\n"
        "PRINT \"SECOND\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("ON GOTO one-based dispatch", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "SECOND\n") != 0) {
        fail_test("ON GOTO one-based dispatch", "selector 2 did not branch to second target");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_on_goto_out_of_range_falls_through(void)
{
    static const char source[] =
        "ON 0 GOTO FIRST, SECOND\n"
        "PRINT \"FALLTHROUGH\"\n"
        "END\n"
        "FIRST:\nPRINT \"FIRST\"\nEND\n"
        "SECOND:\nPRINT \"SECOND\"\nEND\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("ON GOTO out of range", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "FALLTHROUGH\n") != 0) {
        fail_test("ON GOTO out of range", "out-of-range selector did not fall through");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_on_gosub_returns_after_dispatch(void)
{
    static const char source[] =
        "ON 2 GOSUB FIRST, SECOND\n"
        "PRINT \"AFTER\"\n"
        "END\n"
        "FIRST:\nPRINT \"FIRST\"\nRETURN\n"
        "SECOND:\nPRINT \"SECOND\"\nRETURN\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("ON GOSUB dispatch", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "SECOND\nAFTER\n") != 0) {
        fail_test("ON GOSUB dispatch", "GOSUB did not return after selected target");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_clock_intrinsics(void)
{
    static const char source[] =
        "PRINT DATE$\n"
        "PRINT TIME$()\n"
        "PRINT TIMER\n"
        "PRINT TIMER()\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("clock intrinsics", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text,
        "12-28-2026\n12:34:56\n45296\n45296\n") != 0) {
        fail_test("clock intrinsics", "clock intrinsics returned unexpected values");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_randomize_explicit_seed_repeats_sequence(void)
{
    static const char source[] =
        "RANDOMIZE 42\n"
        "A = RND()\n"
        "RANDOMIZE 42\n"
        "B = RND()\n"
        "IF A = B THEN PRINT \"SAME\" ELSE PRINT \"DIFFERENT\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RANDOMIZE explicit seed", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "SAME\n") != 0) {
        fail_test("RANDOMIZE explicit seed", "same seed did not reproduce first RND value");
    }
    cleanup_execution(&vm, &codegen);
}

static void test_randomize_without_seed_uses_clock(void)
{
    static const char source[] =
        "RANDOMIZE\n"
        "A = RND()\n"
        "RANDOMIZE\n"
        "B = RND()\n"
        "IF A = B THEN PRINT \"SAME\" ELSE PRINT \"DIFFERENT\"\n"
        "END\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("RANDOMIZE clock seed", source, &output,
                        &vm, &codegen)) return;
    if (strcmp(output.text, "SAME\n") != 0) {
        fail_test("RANDOMIZE clock seed", "clock supplied seed was not reproducible");
    }
    cleanup_execution(&vm, &codegen);
}


static void test_clock_required_for_timer(void)
{
    static const char source[] = "PRINT TIMER\nEND\n";
    CODEGEN codegen;
    B32_VM vm;
    TEST_CONSOLE output;
    B32_CONSOLE console;
    int ok;

    tests_run++;
    memset(&output, 0, sizeof(output));
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode("clock service required", source, &codegen)) return;
    vm_init(&vm, &codegen.bytecode, &console);
    ok = vm_run(&vm);
    if (ok || vm.error != VM_ERROR_CLOCK) {
        fail_test("clock service required", "missing clock service was not reported");
    }
    vm_destroy(&vm);
    codegen_destroy(&codegen);
}

static void test_clock_required_for_randomize_without_seed(void)
{
    static const char source[] = "RANDOMIZE\nEND\n";
    CODEGEN codegen;
    B32_VM vm;
    TEST_CONSOLE output;
    B32_CONSOLE console;
    int ok;

    tests_run++;
    memset(&output, 0, sizeof(output));
    console.context = &output;
    console.write = fake_write;
    console.newline = fake_newline;
    console.tab = fake_tab;
    console.read_char = fake_read_char;
    if (!build_bytecode("randomize clock required", source, &codegen)) return;
    vm_init(&vm, &codegen.bytecode, &console);
    ok = vm_run(&vm);
    if (ok || vm.error != VM_ERROR_CLOCK) {
        fail_test("randomize clock required", "missing seed provider was not reported");
    }
    vm_destroy(&vm);
    codegen_destroy(&codegen);
}


static void test_stage19_integer_math_and_base_conversions(void)
{
    static const char source[] =
        "PRINT GCD(48, 18)\n"
        "PRINT LCM(12, 18)\n"
        "PRINT CLAMP(50, 0, 30)\n"
        "PRINT CLAMP(-5, 0, 30)\n"
        "PRINT ISODD(-3)\n"
        "PRINT ISEVEN(8)\n"
        "PRINT HEX$(-255)\n"
        "PRINT OCT$(64)\n"
        "PRINT BIN$(5)\n"
        "PRINT HEXVAL(\"FF\")\n"
        "PRINT OCTVAL(\"100\")\n"
        "PRINT BINVAL(\"101\")\n"
        "END\n";
    static const char expected[] =
        "6\n36\n30\n0\n-1\n-1\n-FF\n100\n101\n255\n64\n5\n";
    TEST_CONSOLE output;
    B32_VM vm;
    CODEGEN codegen;

    tests_run++;
    if (!execute_source("Stage 19 integer math and base conversions",
                        source, &output, &vm, &codegen)) {
        return;
    }
    if (strcmp(output.text, expected) != 0) {
        fail_test("Stage 19 math and conversions",
                  "integer helpers or base conversions returned wrong values");
    }
    cleanup_execution(&vm, &codegen);
}

int main(void)
{
    test_integer_arithmetic_and_output();
    test_dynamic_strings_and_concat();
    test_for_loop_and_temporaries();
    test_if_else_and_conditional_jump();
    test_gosub_and_return();
    test_print_separators();
    test_integer_overflow();
    test_division_by_zero();
    test_infinite_loop_step_limit();
    test_boolean_truth_values();
    test_power_and_division_semantics();
    test_select_case_dispatch();
    test_select_case_default_branch();
    test_select_case_ranges_and_is();
    test_select_case_selector_evaluated_once();
    test_option_base_one_arrays();
    test_option_base_applies_to_local_arrays();
    test_option_base_one_rejects_zero_index();
    test_select_case_string_range();
    test_additional_string_intrinsics();
    test_inkey_returns_key_and_empty_string();
    test_inkey_keyboard_error_is_reported();
    test_escaped_string_quotes();
    test_multiplication_overflow();
    test_negative_power_error();
    test_minimum_integer_division();
    test_function_with_value_parameters();
    test_recursive_factorial();
    test_sub_parameter_passed_by_value();
    test_local_variables_are_isolated();
    test_nested_function_calls();
    test_gosub_inside_sub_returns_to_same_frame();
    test_string_function_and_parameter_copy();
    test_recursive_calls_keep_loop_temporaries();
    test_call_stack_overflow_is_reported();
    test_global_alias_inside_function();
    test_explicit_return_from_function();
    test_complete_sample_program();
    test_integer_array_read_write();
    test_string_array_read_write();
    test_array_parameter_is_passed_by_reference();
    test_string_array_parameter_is_passed_by_reference();
    test_local_arrays_are_isolated_during_recursion();
    test_array_upper_bound_error();
    test_array_negative_index_error();
    test_negative_array_bound_error();
    test_array_parameter_in_function();
    test_global_array_alias_inside_sub();
    test_array_read_out_of_bounds();
    test_nested_array_reference_calls();
    test_arrays_example_program();
    test_input_double_value();
    test_double_function_and_parameter_promotion();
    test_input_double_array_element();
    test_input_prompt_and_integer();
    test_input_multiple_values_and_quoted_comma();
    test_input_escaped_quotes();
    test_line_input_preserves_entire_line();
    test_input_repeated_lines_and_crlf();
    test_input_array_element();
    test_input_minimum_integer();
    test_line_input_dynamic_length();
    test_input_unavailable_console();
    test_input_empty_quoted_string();
    test_input_backend_error();
    test_input_invalid_double_is_error();
    test_input_invalid_integer_is_error();
    test_input_out_of_range_integer_is_error();
    test_input_eof_is_reported();
    test_video_commands_and_dimensions();
    test_invalid_color_is_reported();
    test_invalid_locate_is_reported();
    test_missing_video_backend_is_reported();
    test_video_backend_failure_is_reported();
    test_file_print_line_input_eof();
    test_file_input_multiple_fields();
    test_file_eof_loop();
    test_binary_get_put_integer_and_string();
    test_binary_string_with_zero_length();
    test_file_read_after_eof_reports_error();
    test_file_eof_with_crlf();
    test_file_append_mode();
    test_close_all_file_channels();
    test_file_input_into_array_elements();
    test_vm_destroy_closes_open_files();
    test_get_rejects_zero_position();
    test_file_operation_on_unopened_channel();
    test_open_without_filesystem_backend();
    test_on_error_resume_next();
    test_error_string_temporary_is_initialized();
    test_resume_retries_whole_statement();
    test_resume_to_label();
    test_error_handler_catches_function_error();
    test_error_handler_is_not_recursive();
    test_on_error_goto_zero_disables_handler();
    test_error_handler_scoped_to_sub();
    test_error_handler_catches_filesystem_failure();
    test_error_in_loop_condition_uses_loop_statement_context();
    test_resume_without_active_error();
    test_string_intrinsics();
    test_string_intrinsic_edge_cases();
    test_integer_intrinsics();
    test_rnd_intrinsic();
    test_intrinsic_runtime_errors();
    test_intrinsic_overflow_and_invalid_values();
    test_data_read_integer_and_string_items();
    test_restore_default_rewinds_data();
    test_restore_label_selects_data_position();
    test_data_items_in_procedure_source_order();
    test_data_inside_procedure_restore_label();
    test_read_out_of_data_error();
    test_read_data_type_mismatch_error();
    test_read_into_array_elements();
    test_read_into_explicit_string_type();
    test_data_string_with_doubled_quotes();
    test_restore_numeric_label_selects_data_position();
    test_on_goto_selects_one_based_target();
    test_on_goto_out_of_range_falls_through();
    test_on_gosub_returns_after_dispatch();
    test_clock_intrinsics();
    test_stage19_integer_math_and_base_conversions();
    test_randomize_explicit_seed_repeats_sequence();
    test_randomize_without_seed_uses_clock();
    test_clock_required_for_timer();
    test_clock_required_for_randomize_without_seed();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu VM test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu VM test groups completed.\n", tests_run);
    return 0;
}
