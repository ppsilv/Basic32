#include "driver.h"

#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "codegen.h"
#include "vm.h"
#include "memory.h"
#include "bytecode_io.h"
#include "debugger.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define B32_SOURCE_READ_CHUNK 4096UL

static void output_text(const B32_CONSOLE *console, const char *text)
{
    if (console != (const B32_CONSOLE *)0 && text != (const char *)0) {
        (void)b32_console_write((B32_CONSOLE *)console, text,
                                (unsigned long)strlen(text));
    }
}

static void output_slice(const B32_CONSOLE *console, const char *text,
                         unsigned long length)
{
    if (console != (const B32_CONSOLE *)0 && text != (const char *)0 &&
        length > 0UL) {
        (void)b32_console_write((B32_CONSOLE *)console, text, length);
    }
}

static void output_number(const B32_CONSOLE *console,
                          unsigned long value)
{
    char buffer[40];

    sprintf(buffer, "%lu", value);
    output_text(console, buffer);
}

static void output_newline(const B32_CONSOLE *console)
{
    if (console != (const B32_CONSOLE *)0) {
        (void)b32_console_newline((B32_CONSOLE *)console);
    }
}

static int reserve_source(char **source, unsigned long *capacity,
                          unsigned long current_length,
                          unsigned long required)
{
    unsigned long new_capacity;
    char *new_source;

    if (required <= *capacity) {
        return 1;
    }
    new_capacity = (*capacity == 0UL) ? B32_SOURCE_READ_CHUNK : *capacity;
    while (new_capacity < required) {
        if (new_capacity > ULONG_MAX / 2UL) {
            new_capacity = required;
            break;
        }
        new_capacity *= 2UL;
    }
    if (new_capacity == ULONG_MAX) {
        return 0;
    }
    new_source = (char *)b32_memory_alloc(new_capacity + 1UL);
    if (new_source == (char *)0) {
        return 0;
    }
    if (*source != (char *)0 && current_length > 0UL) {
        memcpy(new_source, *source, (size_t)current_length);
    }
    b32_memory_free(*source);
    *source = new_source;
    *capacity = new_capacity;
    return 1;
}

static int load_source(B32_FILESYSTEM *filesystem, const char *path,
                       char **source, unsigned long *source_length)
{
    void *handle;
    unsigned char chunk[B32_SOURCE_READ_CHUNK];
    long count;
    unsigned long length;
    unsigned long required;
    unsigned long capacity;
    char *buffer;
    int success;
    int close_success;

    *source = (char *)0;
    *source_length = 0UL;
    handle = (void *)0;
    buffer = (char *)0;
    capacity = 0UL;
    length = 0UL;

    if (!b32_fs_open(filesystem, path, B32_FS_MODE_INPUT, &handle)) {
        return 0;
    }

    success = 1;
    for (;;) {
        count = b32_fs_read(filesystem, handle, chunk,
                            B32_SOURCE_READ_CHUNK);
        if (count < 0L) {
            success = 0;
            break;
        }
        if (count == 0L) {
            break;
        }
        if ((unsigned long)count > ULONG_MAX - length - 1UL) {
            success = 0;
            break;
        }
        if (memchr(chunk, '\0', (size_t)count) != (void *)0) {
            success = 0;
            break;
        }
        required = length + (unsigned long)count + 1UL;
        if (!reserve_source(&buffer, &capacity, length, required - 1UL)) {
            success = 0;
            break;
        }
        memcpy(buffer + length, chunk, (size_t)count);
        length += (unsigned long)count;
        buffer[length] = '\0';
    }

    close_success = b32_fs_close(filesystem, handle);
    if (!success || !close_success) {
        b32_memory_free(buffer);
        return 0;
    }
    if (buffer == (char *)0) {
        buffer = (char *)b32_memory_alloc(1UL);
        if (buffer == (char *)0) {
            return 0;
        }
        buffer[0] = '\0';
    }
    *source = buffer;
    *source_length = length;
    return 1;
}

static void report_location(const B32_CONSOLE *console, const char *path,
                            unsigned long line, unsigned long column)
{
    output_text(console, path);
    output_text(console, ":");
    output_number(console, line);
    output_text(console, ":");
    output_number(console, column);
    output_text(console, ": ");
}

static void report_source_context(const B32_CONSOLE *console,
                                  const char *source,
                                  unsigned long wanted_line,
                                  unsigned long column)
{
    const char *cursor;
    const char *start;
    const char *end;
    const char *previous_start;
    unsigned long line;
    unsigned long display_line;
    unsigned long length;
    unsigned long shown;
    unsigned long caret;
    unsigned long i;

    if (source == (const char *)0 || wanted_line == 0UL) {
        return;
    }
    cursor = source;
    start = source;
    previous_start = (const char *)0;
    line = 1UL;
    while (line < wanted_line && *cursor != '\0') {
        if (*cursor == '\n' || *cursor == '\r') {
            previous_start = start;
            if (*cursor == '\r' && cursor[1] == '\n') {
                cursor++;
            }
            start = cursor + 1;
            line++;
        }
        cursor++;
    }
    if (line != wanted_line) {
        return;
    }
    display_line = wanted_line;
    end = start;
    while (*end != '\0' && *end != '\n' && *end != '\r') {
        end++;
    }
    /* Parser errors at EOF often point to the empty line after the last
     * source line. Show the preceding line and place the caret at its end. */
    if (start == end && *start == '\0' && previous_start != (const char *)0) {
        display_line = wanted_line - 1UL;
        start = previous_start;
        end = start;
        while (*end != '\0' && *end != '\n' && *end != '\r') {
            end++;
        }
        column = (unsigned long)(end - start) + 1UL;
    }
    length = (unsigned long)(end - start);
    shown = length > 200UL ? 200UL : length;
    output_text(console, "  ");
    output_number(console, display_line);
    output_text(console, " | ");
    output_slice(console, start, shown);
    if (shown < length) {
        output_text(console, "...");
    }
    output_newline(console);
    output_text(console, "    | ");
    caret = (column > 0UL) ? column - 1UL : 0UL;
    if (caret > shown) {
        caret = shown;
    }
    for (i = 0UL; i < caret; i++) {
        (void)b32_console_write((B32_CONSOLE *)console, " ", 1UL);
    }
    output_text(console, "^");
    output_newline(console);
}

static void report_parser_error(const B32_CONSOLE *console,
                                const char *path, const char *source,
                                const PARSER *parser)
{
    report_location(console, path, parser->error_line,
                    parser->error_column);
    if (parser->error == PARSER_ERROR_LEXER) {
        output_text(console, "lexical error: ");
        output_text(console, lexer_error_string(parser->lexer.error));
    } else {
        output_text(console, "syntax error: ");
        output_text(console, parser_error_string(parser->error));
        if (parser->error == PARSER_ERROR_EXPECTED_TOKEN) {
            output_text(console, " (expected ");
            output_text(console, lexer_token_name(parser->expected_token));
            output_text(console, ", received ");
            output_text(console, lexer_token_name(parser->received_token));
            output_text(console, ")");
        }
    }
    output_newline(console);
    report_source_context(console, source, parser->error_line,
                          parser->error_column);
}

static void report_semantic_error(const B32_CONSOLE *console,
                                  const char *path, const char *source,
                                  const SEMANTIC *semantic)
{
    report_location(console, path, semantic->error_line,
                    semantic->error_column);
    output_text(console, "semantic error: ");
    output_text(console, semantic_error_string(semantic->error));
    output_newline(console);
    report_source_context(console, source, semantic->error_line,
                          semantic->error_column);
}

static void report_codegen_error(const B32_CONSOLE *console,
                                 const char *path, const char *source,
                                 const CODEGEN *codegen)
{
    report_location(console, path, codegen->error_line,
                    codegen->error_column);
    output_text(console, "code generation error: ");
    output_text(console, codegen_error_string(codegen->error));
    output_newline(console);
    report_source_context(console, source, codegen->error_line,
                          codegen->error_column);
}

static void dump_bytecode(const B32_CONSOLE *console,
                          const B32_BYTECODE *bytecode)
{
    unsigned long i;
    const B32_INSTRUCTION *instruction;
    char buffer[256];

    output_text(console, "Bytecode listing (in-memory):");
    output_newline(console);
    for (i = 0UL; i < bytecode->instruction_count; i++) {
        instruction = &bytecode->instructions[i];
        sprintf(buffer,
                "%04lu  %-22s integer=%ld operand=%lu auxiliary=%lu source=%lu:%lu",
                i, b32_opcode_name(instruction->opcode),
                instruction->integer, instruction->operand,
                instruction->auxiliary, instruction->line,
                instruction->column);
        output_text(console, buffer);
        if (instruction->text != (char *)0 &&
            instruction->text_length > 0UL) {
            output_text(console, " text=\"");
            output_slice(console, instruction->text,
                         instruction->text_length);
            output_text(console, "\"");
        }
        output_newline(console);
    }
    output_text(console, "Procedures: ");
    output_number(console, bytecode->procedure_count);
    output_newline(console);
}


static int ascii_lower(int value)
{
    if (value >= 'A' && value <= 'Z') {
        return value - 'A' + 'a';
    }
    return value;
}

static int path_has_suffix(const char *path, const char *suffix)
{
    unsigned long path_length;
    unsigned long suffix_length;
    unsigned long i;

    if (path == (const char *)0 || suffix == (const char *)0) {
        return 0;
    }
    path_length = (unsigned long)strlen(path);
    suffix_length = (unsigned long)strlen(suffix);
    if (suffix_length > path_length) {
        return 0;
    }
    for (i = 0UL; i < suffix_length; i++) {
        if (ascii_lower((unsigned char)path[path_length - suffix_length + i]) !=
            ascii_lower((unsigned char)suffix[i])) {
            return 0;
        }
    }
    return 1;
}

static char *default_bytecode_path(const char *source_path)
{
    unsigned long length;
    unsigned long slash;
    unsigned long dot;
    unsigned long output_length;
    char *output;

    length = (unsigned long)strlen(source_path);
    slash = 0UL;
    dot = length;
    while (slash < length) {
        if (source_path[slash] == '/' || source_path[slash] == '\\') {
            dot = length;
        } else if (source_path[slash] == '.') {
            dot = slash;
        }
        slash++;
    }
    if (dot < length && path_has_suffix(source_path, ".bas")) {
        if (dot > ULONG_MAX - 5UL) {
            return (char *)0;
        }
        output_length = dot + 4UL;
        output = (char *)b32_memory_alloc(output_length + 1UL);
        if (output == (char *)0) {
            return (char *)0;
        }
        memcpy(output, source_path, (size_t)dot);
        memcpy(output + dot, ".b32", 5U);
        return output;
    }
    if (length > ULONG_MAX - 5UL) {
        return (char *)0;
    }
    output = (char *)b32_memory_alloc(length + 5UL);
    if (output == (char *)0) {
        return (char *)0;
    }
    memcpy(output, source_path, (size_t)length);
    memcpy(output + length, ".b32", 5U);
    return output;
}

static B32_DRIVER_RESULT run_bytecode_file(const B32_DRIVER_OPTIONS *options,
                                           const B32_CONSOLE *console,
                                           const B32_VIDEO *video,
                                           B32_FILESYSTEM *filesystem,
                                           const B32_CLOCK *clock_service,
                                           const B32_KEYBOARD *keyboard)
{
    B32_BYTECODE bytecode;
    B32_BYTECODE_IO_ERROR io_error;
    B32_VM vm;
    int vm_initialized;
    int success;

    memset(&bytecode, 0, sizeof(bytecode));
    memset(&vm, 0, sizeof(vm));
    vm_initialized = 0;
    if (options->compile_only) {
        output_text(console, "basic32: cannot compile a .b32 bytecode file");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->output_path != (const char *)0) {
        output_text(console, "basic32: -o is only valid when compiling a .bas source");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->verbose) {
        output_text(console, "basic32: loading bytecode ");
        output_text(console, options->source_path);
        output_newline(console);
    }
    if (!b32_bytecode_load(filesystem, options->source_path,
                           &bytecode, &io_error)) {
        output_text(console, "basic32: bytecode load failed: ");
        output_text(console, b32_bytecode_io_error_string(io_error));
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->dump_bytecode) {
        dump_bytecode(console, &bytecode);
    }
    if (options->verbose) {
        output_text(console, "basic32: loaded ");
        output_number(console, bytecode.instruction_count);
        output_text(console, " bytecode instructions");
        output_newline(console);
    }
    vm_init(&vm, &bytecode, console);
    vm_initialized = 1;
    vm_set_video(&vm, video);
    vm_set_filesystem(&vm, filesystem);
    vm_set_clock(&vm, clock_service);
    vm_set_keyboard(&vm, keyboard);
    success = options->debug ?
        b32_debugger_run(&vm, console, options->source_path,
                         (const char *)0) : vm_run(&vm);
    if (!success) {
        report_location(console, options->source_path,
                        vm.error_line, vm.error_column);
        output_text(console, "runtime error: ");
        output_text(console, vm_error_string(vm.error));
        output_newline(console);
        if (vm_initialized) {
            vm_destroy(&vm);
        }
        b32_bytecode_destroy(&bytecode);
        return B32_DRIVER_RUNTIME_ERROR;
    }
    if (options->verbose) {
        output_text(console, "basic32: execution completed in ");
        output_number(console, vm.steps);
        output_text(console, " VM steps");
        output_newline(console);
    }
    vm_destroy(&vm);
    b32_bytecode_destroy(&bytecode);
    return B32_DRIVER_OK;
}

B32_DRIVER_RESULT b32_driver_run(const B32_DRIVER_OPTIONS *options,
                                 const B32_CONSOLE *console,
                                 const B32_VIDEO *video,
                                 B32_FILESYSTEM *filesystem,
                                 const B32_CLOCK *clock_service,
                                 const B32_KEYBOARD *keyboard)
{
    char *source;
    unsigned long source_length;
    PARSER parser;
    SEMANTIC semantic;
    CODEGEN codegen;
    B32_VM vm;
    B32_BYTECODE_IO_ERROR bytecode_io_error;
    const B32_BYTECODE *active_bytecode;
    char *generated_output_path;
    const char *output_path;
    AST_NODE *program;
    int parser_initialized;
    int semantic_initialized;
    int codegen_initialized;
    int vm_initialized;
    int success;
    B32_DRIVER_RESULT result;

    source = (char *)0;
    source_length = 0UL;
    program = (AST_NODE *)0;
    parser_initialized = 0;
    semantic_initialized = 0;
    codegen_initialized = 0;
    vm_initialized = 0;
    active_bytecode = (const B32_BYTECODE *)0;
    generated_output_path = (char *)0;
    output_path = (const char *)0;
    success = 0;
    result = B32_DRIVER_COMPILE_ERROR;
    memset(&parser, 0, sizeof(parser));
    memset(&semantic, 0, sizeof(semantic));
    memset(&codegen, 0, sizeof(codegen));
    memset(&vm, 0, sizeof(vm));

    if (options == (const B32_DRIVER_OPTIONS *)0 ||
        options->source_path == (const char *)0 ||
        console == (const B32_CONSOLE *)0 ||
        filesystem == (B32_FILESYSTEM *)0) {
        output_text(console, "basic32: invalid driver configuration");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->output_path != (const char *)0 && !options->compile_only) {
        output_text(console, "basic32: output path requires compile-only mode");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->debug && options->compile_only) {
        output_text(console, "basic32: debugger requires execution mode");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->compile_only && options->output_path != (const char *)0 &&
        !path_has_suffix(options->output_path, ".b32")) {
        output_text(console, "basic32: bytecode output file must use the .b32 extension");
        output_newline(console);
        return B32_DRIVER_INPUT_ERROR;
    }
    if (options->input_bytecode) {
        return run_bytecode_file(options, console, video, filesystem,
                                 clock_service, keyboard);
    }

    if (options->verbose) {
        output_text(console, "basic32: loading ");
        output_text(console, options->source_path);
        output_newline(console);
    }
    if (!load_source(filesystem, options->source_path,
                     &source, &source_length)) {
        output_text(console, "basic32: cannot read source file or source contains a NUL byte: ");
        output_text(console, options->source_path);
        output_newline(console);
        result = B32_DRIVER_INPUT_ERROR;
        goto cleanup;
    }
    (void)source_length;

    if (options->verbose) {
        output_text(console, "basic32: parsing source");
        output_newline(console);
    }
    parser_init(&parser, source);
    parser_initialized = 1;
    if (!parser_parse(&parser, &program)) {
        report_parser_error(console, options->source_path, source, &parser);
        result = B32_DRIVER_COMPILE_ERROR;
        goto cleanup;
    }

    if (options->verbose) {
        output_text(console, "basic32: semantic analysis");
        output_newline(console);
    }
    semantic_init(&semantic);
    semantic_initialized = 1;
    if (!semantic_analyze(&semantic, program)) {
        report_semantic_error(console, options->source_path, source, &semantic);
        result = B32_DRIVER_COMPILE_ERROR;
        goto cleanup;
    }

    if (options->verbose) {
        output_text(console, "basic32: generating bytecode");
        output_newline(console);
    }
    codegen_init(&codegen);
    codegen_initialized = 1;
    if (!codegen_generate(&codegen, program)) {
        report_codegen_error(console, options->source_path, source, &codegen);
        result = B32_DRIVER_COMPILE_ERROR;
        goto cleanup;
    }

    active_bytecode = &codegen.bytecode;
    if (options->verbose) {
        output_text(console, "basic32: generated ");
        output_number(console, codegen.bytecode.instruction_count);
        output_text(console, " instructions");
        output_newline(console);
    }
    if (options->dump_bytecode) {
        dump_bytecode(console, active_bytecode);
    }
    if (options->compile_only) {
        output_path = options->output_path;
        if (output_path == (const char *)0) {
            generated_output_path = default_bytecode_path(options->source_path);
            output_path = generated_output_path;
        }
        if (output_path == (const char *)0) {
            output_text(console, "basic32: cannot allocate output path");
            output_newline(console);
            result = B32_DRIVER_INPUT_ERROR;
            goto cleanup;
        }
        if (!b32_bytecode_save(filesystem, output_path, active_bytecode,
                               &bytecode_io_error)) {
            output_text(console, "basic32: bytecode save failed: ");
            output_text(console,
                        b32_bytecode_io_error_string(bytecode_io_error));
            output_newline(console);
            result = B32_DRIVER_INPUT_ERROR;
            goto cleanup;
        }
        output_text(console, "basic32: bytecode written to ");
        output_text(console, output_path);
        output_newline(console);
        result = B32_DRIVER_OK;
        goto cleanup;
    }

    if (options->verbose) {
        output_text(console, "basic32: executing program");
        output_newline(console);
    }
    vm_init(&vm, active_bytecode, console);
    vm_initialized = 1;
    vm_set_video(&vm, video);
    vm_set_filesystem(&vm, filesystem);
    vm_set_clock(&vm, clock_service);
    vm_set_keyboard(&vm, keyboard);
    success = options->debug ?
        b32_debugger_run(&vm, console, options->source_path, source) :
        vm_run(&vm);
    if (!success) {
        report_location(console, options->source_path,
                        vm.error_line, vm.error_column);
        output_text(console, "runtime error: ");
        output_text(console, vm_error_string(vm.error));
        output_newline(console);
        report_source_context(console, source, vm.error_line,
                              vm.error_column);
        result = B32_DRIVER_RUNTIME_ERROR;
        goto cleanup;
    }
    if (options->verbose) {
        output_text(console, "basic32: execution completed in ");
        output_number(console, vm.steps);
        output_text(console, " VM steps");
        output_newline(console);
    }
    result = B32_DRIVER_OK;

cleanup:
    if (vm_initialized) {
        vm_destroy(&vm);
    }
    if (codegen_initialized) {
        codegen_destroy(&codegen);
    }
    if (semantic_initialized) {
        semantic_destroy(&semantic);
    }
    if (program != (AST_NODE *)0) {
        ast_destroy(program);
    }
    if (parser_initialized) {
        parser_destroy(&parser);
    }
    b32_memory_free(source);
    b32_memory_free(generated_output_path);
    return result;
}
