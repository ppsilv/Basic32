#include "debugger.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define B32_DEBUG_MAX_BREAKPOINTS 64UL
#define B32_DEBUG_COMMAND_SIZE 256UL

typedef struct {
    unsigned long lines[B32_DEBUG_MAX_BREAKPOINTS];
    unsigned long count;
} B32_DEBUG_BREAKPOINTS;

static void debug_write(const B32_CONSOLE *console, const char *text)
{
    if (text != (const char *)0) {
        (void)b32_console_write((B32_CONSOLE *)console, text,
                                (unsigned long)strlen(text));
    }
}

static void debug_newline(const B32_CONSOLE *console)
{
    (void)b32_console_newline((B32_CONSOLE *)console);
}

static void debug_number(const B32_CONSOLE *console, unsigned long number)
{
    char buffer[40];

    sprintf(buffer, "%lu", number);
    debug_write(console, buffer);
}

static int debug_read_command(const B32_CONSOLE *console,
                              char *buffer, unsigned long capacity)
{
    unsigned long length;
    int character;
    int overflow;

    if (buffer == (char *)0 || capacity < 2UL) {
        return 0;
    }
    length = 0UL;
    overflow = 0;
    for (;;) {
        character = b32_console_read_char((B32_CONSOLE *)console);
        if (character < 0) {
            if (character == -1 && length > 0UL) {
                break;
            }
            return 0;
        }
        if (character == '\n' || character == '\r') {
            break;
        }
        if (length + 1UL < capacity) {
            buffer[length++] = (char)character;
        } else {
            overflow = 1;
        }
    }
    buffer[length] = '\0';
    return overflow ? -1 : 1;
}

static int ascii_equal_char(char left, char right)
{
    if (left >= 'A' && left <= 'Z') {
        left = (char)(left - 'A' + 'a');
    }
    if (right >= 'A' && right <= 'Z') {
        right = (char)(right - 'A' + 'a');
    }
    return left == right;
}

static int ascii_equal_text(const char *left, const char *right)
{
    unsigned long i;

    if (left == (const char *)0 || right == (const char *)0) {
        return 0;
    }
    if (strlen(left) != strlen(right)) {
        return 0;
    }
    for (i = 0UL; left[i] != '\0'; i++) {
        if (!ascii_equal_char(left[i], right[i])) {
            return 0;
        }
    }
    return 1;
}

static char *skip_spaces(char *text)
{
    while (*text == ' ' || *text == '\t') {
        text++;
    }
    return text;
}

static int parse_line_number(const char *text, unsigned long *value)
{
    unsigned long number;
    unsigned long digit;

    if (text == (const char *)0 || *text == '\0') {
        return 0;
    }
    number = 0UL;
    while (*text >= '0' && *text <= '9') {
        digit = (unsigned long)(*text - '0');
        if (number > ((unsigned long)(~0UL) - digit) / 10UL) {
            return 0;
        }
        number = number * 10UL + digit;
        text++;
    }
    if (*skip_spaces((char *)text) != '\0') {
        return 0;
    }
    *value = number;
    return 1;
}

static int breakpoint_find(const B32_DEBUG_BREAKPOINTS *breakpoints,
                           unsigned long line, unsigned long *index)
{
    unsigned long i;

    for (i = 0UL; i < breakpoints->count; i++) {
        if (breakpoints->lines[i] == line) {
            if (index != (unsigned long *)0) {
                *index = i;
            }
            return 1;
        }
    }
    return 0;
}

static void print_source_line(const B32_CONSOLE *console,
                              const char *source, unsigned long wanted_line)
{
    const char *start;
    const char *end;
    unsigned long line;
    unsigned long length;

    if (source == (const char *)0 || wanted_line == 0UL) {
        debug_write(console, "  (source text unavailable)");
        debug_newline(console);
        return;
    }
    start = source;
    line = 1UL;
    while (line < wanted_line && *start != '\0') {
        if (*start == '\r') {
            if (start[1] == '\n') {
                start++;
            }
            line++;
        } else if (*start == '\n') {
            line++;
        }
        start++;
    }
    if (line != wanted_line) {
        debug_write(console, "  (source line unavailable)");
        debug_newline(console);
        return;
    }
    end = start;
    while (*end != '\0' && *end != '\n' && *end != '\r') {
        end++;
    }
    length = (unsigned long)(end - start);
    debug_write(console, "  ");
    debug_number(console, wanted_line);
    debug_write(console, " | ");
    if (length > 240UL) {
        (void)b32_console_write((B32_CONSOLE *)console, start, 240UL);
        debug_write(console, "...");
    } else if (length > 0UL) {
        (void)b32_console_write((B32_CONSOLE *)console, start, length);
    }
    debug_newline(console);
}

static void print_variable(const B32_CONSOLE *console, B32_VM *vm,
                           const char *name)
{
    B32_VALUE value;
    int is_array;
    long lower;
    long upper;
    unsigned long length;

    b32_value_init(&value);
    is_array = 0;
    lower = 0L;
    upper = -1L;
    length = (unsigned long)strlen(name);
    if (!vm_debug_get_variable(vm, name, length, &value,
                               &is_array, &lower, &upper)) {
        debug_write(console, "unknown variable: ");
        debug_write(console, name);
        debug_newline(console);
        b32_value_destroy(&value);
        return;
    }
    debug_write(console, name);
    debug_write(console, " = ");
    if (is_array) {
        debug_write(console, "ARRAY [");
        if (lower < 0L) {
            debug_write(console, "-");
            debug_number(console, (unsigned long)(-lower));
        } else {
            debug_number(console, (unsigned long)lower);
        }
        debug_write(console, ".. ");
        if (upper < 0L) {
            debug_write(console, "-");
            debug_number(console, (unsigned long)(-upper));
        } else {
            debug_number(console, (unsigned long)upper);
        }
        debug_write(console, "]");
    } else if (value.type == B32_TYPE_INTEGER) {
        char buffer[40];
        sprintf(buffer, "%ld", value.integer);
        debug_write(console, buffer);
    } else if (value.type == B32_TYPE_DOUBLE) {
        char buffer[64];
        sprintf(buffer, "%.15g", value.real);
        debug_write(console, buffer);
    } else if (value.type == B32_TYPE_STRING) {
        debug_write(console, "\"");
        if (value.string != (char *)0 && value.string_length > 0UL) {
            (void)b32_console_write((B32_CONSOLE *)console, value.string,
                                    value.string_length);
        }
        debug_write(console, "\"");
    } else {
        debug_write(console, "<value>");
    }
    debug_newline(console);
    b32_value_destroy(&value);
}

static int parse_array_reference(char *text, char *name,
                                 unsigned long name_capacity,
                                 long *array_index)
{
    char *open;
    char *close;
    char *end;
    long index_value;
    unsigned long name_length;

    open = strchr(text, '(');
    if (open == (char *)0) {
        return 0;
    }
    close = strrchr(open + 1, ')');
    if (close == (char *)0) {
        return 0;
    }
    end = close + 1;
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    *open = '\0';
    name_length = (unsigned long)strlen(text);
    while (name_length > 0UL &&
           (text[name_length - 1UL] == ' ' || text[name_length - 1UL] == '\t')) {
        text[--name_length] = '\0';
    }
    if (name_length == 0UL || name_length >= name_capacity) {
        return 0;
    }
    memcpy(name, text, name_length + 1UL);
    *close = '\0';
    text = skip_spaces(open + 1);
    if (*text == '\0') {
        return 0;
    }
    index_value = strtol(text, &end, 10);
    if (end == text) {
        return 0;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    *array_index = index_value;
    return 1;
}

static void print_array_element(const B32_CONSOLE *console, B32_VM *vm,
                                const char *name, long array_index)
{
    B32_VALUE value;
    long lower;
    long upper;
    int found;
    char buffer[48];

    b32_value_init(&value);
    lower = 0L;
    upper = -1L;
    found = vm_debug_get_array_element(vm, name,
        (unsigned long)strlen(name), array_index, &value, &lower, &upper);
    if (!found) {
        debug_write(console, "array element unavailable: ");
        debug_write(console, name);
        debug_newline(console);
        b32_value_destroy(&value);
        return;
    }
    debug_write(console, name);
    sprintf(buffer, "(%ld) = ", array_index);
    debug_write(console, buffer);
    if (value.type == B32_TYPE_INTEGER) {
        sprintf(buffer, "%ld", value.integer);
        debug_write(console, buffer);
    } else if (value.type == B32_TYPE_DOUBLE) {
        sprintf(buffer, "%.15g", value.real);
        debug_write(console, buffer);
    } else if (value.type == B32_TYPE_STRING) {
        debug_write(console, "\"");
        if (value.string != (char *)0 && value.string_length > 0UL) {
            (void)b32_console_write((B32_CONSOLE *)console, value.string,
                                    value.string_length);
        }
        debug_write(console, "\"");
    }
    debug_newline(console);
    b32_value_destroy(&value);
}

static void print_backtrace(const B32_CONSOLE *console, B32_VM *vm)
{
    const char *name;
    unsigned long name_length;
    unsigned long line;
    unsigned long column;
    unsigned long depth;
    unsigned long i;
    int is_function;
    char buffer[80];

    depth = vm_debug_get_call_depth(vm);
    debug_write(console, "Call stack (most recent first):");
    debug_newline(console);
    for (i = 0UL; i <= depth; i++) {
        if (!vm_debug_get_call_frame(vm, i, &name, &name_length,
                                     &line, &column, &is_function)) {
            continue;
        }
        sprintf(buffer, "#%lu ", i);
        debug_write(console, buffer);
        (void)b32_console_write((B32_CONSOLE *)console, name, name_length);
        if (i < depth) {
            debug_write(console, is_function ? " [FUNCTION]" : " [SUB]");
        }
        if (line > 0UL) {
            sprintf(buffer, " at %lu:%lu", line, column);
            debug_write(console, buffer);
        }
        debug_newline(console);
    }
}

static void print_help(const B32_CONSOLE *console)
{
    debug_write(console, "Debugger commands:"); debug_newline(console);
    debug_write(console, "  step (s)          step into one BASIC statement"); debug_newline(console);
    debug_write(console, "  next (n)          step over SUB/FUNCTION calls"); debug_newline(console);
    debug_write(console, "  finish            step out of the current procedure"); debug_newline(console);
    debug_write(console, "  continue (c)      run until a breakpoint or program end"); debug_newline(console);
    debug_write(console, "  break LINE        set a source-line breakpoint"); debug_newline(console);
    debug_write(console, "  delete LINE       remove a breakpoint"); debug_newline(console);
    debug_write(console, "  print NAME        inspect a scalar or array bounds"); debug_newline(console);
    debug_write(console, "  print ARRAY(INDEX) inspect one array element"); debug_newline(console);
    debug_write(console, "  backtrace (bt)    show active SUB/FUNCTION calls"); debug_newline(console);
    debug_write(console, "  list              show the next source line"); debug_newline(console);
    debug_write(console, "  where             show current source location"); debug_newline(console);
    debug_write(console, "  help              show this help"); debug_newline(console);
    debug_write(console, "  quit (q)          stop the program"); debug_newline(console);
}

static void report_location(const B32_CONSOLE *console, const char *path,
                            unsigned long line, unsigned long column,
                            const char *source)
{
    debug_write(console, path != (const char *)0 ? path : "<bytecode>");
    debug_write(console, ":");
    debug_number(console, line);
    debug_write(console, ":");
    debug_number(console, column);
    debug_newline(console);
    print_source_line(console, source, line);
}

int b32_debugger_run(B32_VM *vm, const B32_CONSOLE *console,
                     const char *source_path, const char *source_text)
{
    B32_DEBUG_BREAKPOINTS breakpoints;
    char command[B32_DEBUG_COMMAND_SIZE];
    char *argument;
    char *separator;
    unsigned long line;
    unsigned long column;
    unsigned long number;
    unsigned long index;
    char array_name[64];
    long array_index;
    int running;
    int skip_breakpoint_once;
    int read_status;
    int result;

    if (vm == (B32_VM *)0 || console == (const B32_CONSOLE *)0 ||
        console->read_char == (B32_CONSOLE_READ_CHAR_FN)0) {
        return 0;
    }
    memset(&breakpoints, 0, sizeof(breakpoints));
    running = 0;
    skip_breakpoint_once = 0;
    result = 0;

    for (;;) {
        if (!vm_debug_next_statement(vm, &line, &column)) {
            result = (vm->status == VM_STATUS_HALTED ||
                      vm->status == VM_STATUS_STOPPED);
            break;
        }
        if (running) {
            if (skip_breakpoint_once) {
                skip_breakpoint_once = 0;
            } else if (breakpoint_find(&breakpoints, line,
                                      (unsigned long *)0)) {
                running = 0;
                debug_write(console, "Breakpoint hit.");
                debug_newline(console);
            } else {
                if (!vm_debug_step_statement(vm) &&
                    vm->status == VM_STATUS_ERROR) {
                    result = 0;
                    break;
                }
                continue;
            }
            if (running) {
                if (!vm_debug_step_statement(vm) &&
                    vm->status == VM_STATUS_ERROR) {
                    result = 0;
                    break;
                }
                continue;
            }
        }

        report_location(console, source_path, line, column, source_text);
        debug_write(console, "b32> ");
        read_status = debug_read_command(console, command,
                                         B32_DEBUG_COMMAND_SIZE);
        if (read_status <= 0) {
            if (read_status < 0) {
                debug_write(console, "debugger: command too long");
                debug_newline(console);
                continue;
            }
            vm_debug_stop(vm);
            result = 1;
            break;
        }
        argument = skip_spaces(command);
        separator = argument;
        while (*separator != '\0' && *separator != ' ' && *separator != '\t') {
            separator++;
        }
        if (*separator != '\0') {
            *separator++ = '\0';
            separator = skip_spaces(separator);
        } else {
            separator = (char *)"";
        }

        if (ascii_equal_text(argument, "s") ||
            ascii_equal_text(argument, "step")) {
            if (!vm_debug_step_statement(vm) &&
                vm->status == VM_STATUS_ERROR) {
                result = 0;
                break;
            }
        } else if (ascii_equal_text(argument, "n") ||
                   ascii_equal_text(argument, "next")) {
            if (!vm_debug_step_over_statement(vm) &&
                vm->status == VM_STATUS_ERROR) {
                result = 0;
                break;
            }
        } else if (ascii_equal_text(argument, "finish") ||
                   ascii_equal_text(argument, "out")) {
            if (!vm_debug_step_out(vm)) {
                debug_write(console, "not inside a SUB/FUNCTION");
                debug_newline(console);
            }
        } else if (ascii_equal_text(argument, "bt") ||
                   ascii_equal_text(argument, "backtrace")) {
            print_backtrace(console, vm);
        } else if (ascii_equal_text(argument, "c") ||
                   ascii_equal_text(argument, "continue")) {
            running = 1;
            skip_breakpoint_once = 1;
        } else if (ascii_equal_text(argument, "b") ||
                   ascii_equal_text(argument, "break")) {
            if (!parse_line_number(separator, &number) || number == 0UL) {
                debug_write(console, "usage: break LINE");
                debug_newline(console);
            } else if (breakpoint_find(&breakpoints, number,
                                       (unsigned long *)0)) {
                debug_write(console, "breakpoint already exists");
                debug_newline(console);
            } else if (breakpoints.count >= B32_DEBUG_MAX_BREAKPOINTS) {
                debug_write(console, "too many breakpoints");
                debug_newline(console);
            } else {
                breakpoints.lines[breakpoints.count++] = number;
                debug_write(console, "breakpoint set at line ");
                debug_number(console, number);
                debug_newline(console);
            }
        } else if (ascii_equal_text(argument, "d") ||
                   ascii_equal_text(argument, "delete")) {
            if (!parse_line_number(separator, &number) ||
                !breakpoint_find(&breakpoints, number, &index)) {
                debug_write(console, "breakpoint not found");
                debug_newline(console);
            } else {
                for (; index + 1UL < breakpoints.count; index++) {
                    breakpoints.lines[index] = breakpoints.lines[index + 1UL];
                }
                breakpoints.count--;
                debug_write(console, "breakpoint removed");
                debug_newline(console);
            }
        } else if (ascii_equal_text(argument, "p") ||
                   ascii_equal_text(argument, "print")) {
            if (*separator == '\0') {
                debug_write(console, "usage: print NAME");
                debug_newline(console);
            } else {
                unsigned long i;
                for (i = 0UL; separator[i] != '\0'; i++) {
                    if (separator[i] == ' ' || separator[i] == '\t') {
                        separator[i] = '\0';
                        break;
                    }
                }
                if (parse_array_reference(separator, array_name,
                                          (unsigned long)sizeof(array_name),
                                          &array_index)) {
                    print_array_element(console, vm, array_name, array_index);
                } else {
                    print_variable(console, vm, separator);
                }
            }
        } else if (ascii_equal_text(argument, "l") ||
                   ascii_equal_text(argument, "list")) {
            print_source_line(console, source_text, line);
        } else if (ascii_equal_text(argument, "w") ||
                   ascii_equal_text(argument, "where")) {
            report_location(console, source_path, line, column, source_text);
        } else if (ascii_equal_text(argument, "h") ||
                   ascii_equal_text(argument, "help")) {
            print_help(console);
        } else if (ascii_equal_text(argument, "q") ||
                   ascii_equal_text(argument, "quit")) {
            vm_debug_stop(vm);
            result = 1;
            break;
        } else if (*argument == '\0') {
            /* Empty command repeats the current prompt. */
        } else {
            debug_write(console, "unknown debugger command; type help");
            debug_newline(console);
        }
    }
    return result;
}
