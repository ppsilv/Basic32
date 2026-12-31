#include "vm.h"

#include "memory.h"
#include "strings.h"
#include "mathint.h"
#include "clock.h"

#include <string.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define B32_I32_MIN (-2147483647L - 1L)
#define B32_I32_MAX 2147483647L

static int vm_reserve_input_buffer(B32_VM *vm, unsigned long needed);
static int vm_try_error_handler(B32_VM *vm, B32_VM_ERROR error,
                                unsigned long instruction_pc);
static void vm_pop_call_frame(B32_VM *vm);

static void vm_values_destroy(B32_VALUE *values, unsigned long count)
{
    unsigned long i;

    if (values == (B32_VALUE *)0) {
        return;
    }
    for (i = 0UL; i < count; i++) {
        b32_value_destroy(&values[i]);
    }
    b32_memory_free(values);
}

static int vm_values_clone(B32_VALUE **destination,
                           unsigned long *destination_count,
                           const B32_VALUE *source, unsigned long count)
{
    B32_VALUE *items;
    unsigned long i;

    *destination = (B32_VALUE *)0;
    *destination_count = 0UL;
    if (count == 0UL) {
        return 1;
    }
    if (source == (const B32_VALUE *)0 ||
        count > (unsigned long)(~0UL) / (unsigned long)sizeof(B32_VALUE)) {
        return 0;
    }
    items = (B32_VALUE *)b32_memory_alloc(
        count * (unsigned long)sizeof(B32_VALUE));
    if (items == (B32_VALUE *)0) {
        return 0;
    }
    for (i = 0UL; i < count; i++) {
        b32_value_init(&items[i]);
    }
    for (i = 0UL; i < count; i++) {
        if (!b32_value_copy(&items[i], &source[i])) {
            vm_values_destroy(items, count);
            return 0;
        }
    }
    *destination = items;
    *destination_count = count;
    return 1;
}

static void vm_error_context_clear(B32_VM_ERROR_CONTEXT *context)
{
    if (context == (B32_VM_ERROR_CONTEXT *)0) {
        return;
    }
    vm_values_destroy(context->stack_values, context->stack_count);
    memset(context, 0, sizeof(B32_VM_ERROR_CONTEXT));
}

static int vm_error_context_copy(B32_VM_ERROR_CONTEXT *destination,
                                 const B32_VM_ERROR_CONTEXT *source)
{
    B32_VM_ERROR_CONTEXT copy;

    memset(&copy, 0, sizeof(copy));
    copy.enabled = source->enabled;
    copy.target_pc = source->target_pc;
    copy.call_depth = source->call_depth;
    if (!vm_values_clone(&copy.stack_values, &copy.stack_count,
                         source->stack_values, source->stack_count)) {
        return 0;
    }
    vm_error_context_clear(destination);
    *destination = copy;
    return 1;
}

static int vm_stack_replace(B32_VM *vm, const B32_VALUE *values,
                            unsigned long count)
{
    unsigned long i;

    b32_stack_clear(&vm->stack);
    for (i = 0UL; i < count; i++) {
        if (!b32_stack_push(&vm->stack, &values[i])) {
            return 0;
        }
    }
    return 1;
}

static int vm_error_is_recoverable(B32_VM_ERROR error)
{
    switch (error) {
        case VM_ERROR_INTEGER_OVERFLOW:
        case VM_ERROR_DIVISION_BY_ZERO:
        case VM_ERROR_INVALID_TYPE:
        case VM_ERROR_NEGATIVE_EXPONENT:
        case VM_ERROR_ARRAY_BOUNDS:
        case VM_ERROR_INVALID_ARRAY_BOUND:
        case VM_ERROR_NOT_ARRAY:
        case VM_ERROR_INPUT_UNAVAILABLE:
        case VM_ERROR_INPUT_EOF:
        case VM_ERROR_INPUT_FORMAT:
        case VM_ERROR_VIDEO:
        case VM_ERROR_INVALID_VIDEO_PARAMETER:
        case VM_ERROR_FILESYSTEM:
        case VM_ERROR_FILE_CHANNEL:
        case VM_ERROR_FILE_EOF:
        case VM_ERROR_FILE_FORMAT:
        case VM_ERROR_INVALID_FILE_POSITION:
        case VM_ERROR_CONSOLE:
        case VM_ERROR_INVALID_INTRINSIC_ARGUMENT:
        case VM_ERROR_DOUBLE_RANGE:
        case VM_ERROR_NUMERIC_CONVERSION:
        case VM_ERROR_OUT_OF_DATA:
        case VM_ERROR_DATA_TYPE:
        case VM_ERROR_CLOCK:
            return 1;
        default:
            return 0;
    }
}

static void vm_fail(B32_VM *vm, B32_VM_ERROR error,
                    unsigned long instruction_pc)
{
    const B32_INSTRUCTION *instruction;

    if (vm->error != VM_ERROR_NONE) {
        return;
    }
    vm->error = error;
    vm->error_pc = instruction_pc;
    if (vm->bytecode != (const B32_BYTECODE *)0 &&
        instruction_pc < vm->bytecode->instruction_count) {
        instruction = &vm->bytecode->instructions[instruction_pc];
        vm->error_line = instruction->line;
        vm->error_column = instruction->column;
    }
    vm->status = VM_STATUS_ERROR;
    if (vm_try_error_handler(vm, error, instruction_pc)) {
        vm->error = VM_ERROR_NONE;
        vm->status = VM_STATUS_RUNNING;
    }
}

static int ascii_equal(const char *left, unsigned long left_length,
                       const char *right, unsigned long right_length)
{
    unsigned long i;
    int a;
    int b;

    if (left_length != right_length) {
        return 0;
    }
    for (i = 0UL; i < left_length; i++) {
        a = (unsigned char)left[i];
        b = (unsigned char)right[i];
        if (a >= 'a' && a <= 'z') {
            a -= ('a' - 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b -= ('a' - 'A');
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

static B32_VALUE_TYPE vm_type_from_name(const char *name,
                                        unsigned long name_length)
{
    if (name_length > 0UL && name[name_length - 1UL] == '$') {
        return B32_TYPE_STRING;
    }
    return B32_TYPE_INTEGER;
}

static char *vm_copy_text(const char *text, unsigned long length)
{
    char *copy;

    if (length > (unsigned long)(~0UL) - 1UL) {
        return (char *)0;
    }
    copy = (char *)b32_memory_alloc(length + 1UL);
    if (copy == (char *)0) {
        return (char *)0;
    }
    if (length > 0UL) {
        memcpy(copy, text, (size_t)length);
    }
    copy[length] = '\0';
    return copy;
}

static int is_i32(long value)
{
    return value >= B32_I32_MIN && value <= B32_I32_MAX;
}

static int push_value(B32_VM *vm, const B32_VALUE *value,
                      unsigned long instruction_pc)
{
    if (!b32_stack_push(&vm->stack, value)) {
        vm_fail(vm, (vm->stack.count >= vm->stack.limit) ?
                VM_ERROR_STACK_OVERFLOW : VM_ERROR_OUT_OF_MEMORY,
                instruction_pc);
        return 0;
    }
    return 1;
}

static int push_integer(B32_VM *vm, long integer,
                        unsigned long instruction_pc)
{
    B32_VALUE value;

    if (!is_i32(integer)) {
        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
        return 0;
    }
    b32_value_init(&value);
    b32_value_set_integer(&value, integer);
    if (!push_value(vm, &value, instruction_pc)) {
        b32_value_destroy(&value);
        return 0;
    }
    b32_value_destroy(&value);
    return 1;
}

static int push_double(B32_VM *vm, double real,
                       unsigned long instruction_pc)
{
    B32_VALUE value;

    if (real != real || real > DBL_MAX || real < -DBL_MAX) {
        vm_fail(vm, VM_ERROR_DOUBLE_RANGE, instruction_pc);
        return 0;
    }
    b32_value_init(&value);
    b32_value_set_double(&value, real);
    if (!push_value(vm, &value, instruction_pc)) {
        b32_value_destroy(&value);
        return 0;
    }
    b32_value_destroy(&value);
    return 1;
}

static int vm_parse_double(const char *text, unsigned long length,
                           double *result)
{
    char *end;
    double value;

    if (text == (const char *)0 || result == (double *)0 || length == 0UL) {
        return 0;
    }
    errno = 0;
    value = strtod(text, &end);
    if (end != text + length || errno == ERANGE ||
        value != value || value > DBL_MAX || value < -DBL_MAX) {
        return 0;
    }
    *result = value;
    return 1;
}

static int pop_value(B32_VM *vm, B32_VALUE *value,
                     unsigned long instruction_pc)
{
    b32_value_init(value);
    if (!b32_stack_pop(&vm->stack, value)) {
        vm_fail(vm, VM_ERROR_STACK_UNDERFLOW, instruction_pc);
        return 0;
    }
    return 1;
}

static int pop_integer(B32_VM *vm, long *integer,
                       unsigned long instruction_pc)
{
    B32_VALUE value;

    b32_value_init(&value);
    if (!pop_value(vm, &value, instruction_pc)) {
        return 0;
    }
    if (value.type != B32_TYPE_INTEGER) {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    *integer = value.integer;
    b32_value_destroy(&value);
    return 1;
}

static int stack_binary_values(B32_VM *vm, B32_VALUE *left,
                               B32_VALUE *right,
                               unsigned long instruction_pc)
{
    b32_value_init(left);
    b32_value_init(right);
    if (!pop_value(vm, right, instruction_pc)) {
        return 0;
    }
    if (!pop_value(vm, left, instruction_pc)) {
        b32_value_destroy(right);
        return 0;
    }
    return 1;
}

static int checked_add(long left, long right, long *result)
{
    if ((right > 0L && left > B32_I32_MAX - right) ||
        (right < 0L && left < B32_I32_MIN - right)) {
        return 0;
    }
    *result = left + right;
    return 1;
}

static int checked_subtract(long left, long right, long *result)
{
    if ((right < 0L && left > B32_I32_MAX + right) ||
        (right > 0L && left < B32_I32_MIN + right)) {
        return 0;
    }
    *result = left - right;
    return 1;
}

static int checked_multiply(long left, long right, long *result)
{
    unsigned long left_magnitude;
    unsigned long right_magnitude;
    unsigned long limit;
    unsigned long product;
    int negative;

    if (left == 0L || right == 0L) {
        *result = 0L;
        return 1;
    }
    left_magnitude = (left < 0L) ?
        (unsigned long)(-(left + 1L)) + 1UL : (unsigned long)left;
    right_magnitude = (right < 0L) ?
        (unsigned long)(-(right + 1L)) + 1UL : (unsigned long)right;
    negative = ((left < 0L) != (right < 0L));
    limit = negative ? 2147483648UL : 2147483647UL;
    if (right_magnitude > limit / left_magnitude) {
        return 0;
    }
    product = left_magnitude * right_magnitude;
    if (negative) {
        if (product == 2147483648UL) {
            *result = B32_I32_MIN;
        } else {
            *result = -(long)product;
        }
    } else {
        *result = (long)product;
    }
    return 1;
}

static int checked_divide(long left, long right, long *result)
{
    unsigned long left_magnitude;
    unsigned long right_magnitude;
    unsigned long quotient;
    int negative;

    if (right == 0L || (left == B32_I32_MIN && right == -1L)) {
        return 0;
    }
    left_magnitude = (left < 0L) ?
        (unsigned long)(-(left + 1L)) + 1UL : (unsigned long)left;
    right_magnitude = (right < 0L) ?
        (unsigned long)(-(right + 1L)) + 1UL : (unsigned long)right;
    quotient = left_magnitude / right_magnitude;
    negative = ((left < 0L) != (right < 0L));
    if (negative) {
        if (quotient == 2147483648UL) {
            *result = B32_I32_MIN;
        } else {
            *result = -(long)quotient;
        }
    } else {
        *result = (long)quotient;
    }
    return 1;
}

static int checked_modulo(long left, long right, long *result)
{
    unsigned long left_magnitude;
    unsigned long right_magnitude;
    unsigned long remainder;

    if (right == 0L) {
        return 0;
    }
    if (left == B32_I32_MIN && right == -1L) {
        *result = 0L;
        return 1;
    }
    left_magnitude = (left < 0L) ?
        (unsigned long)(-(left + 1L)) + 1UL : (unsigned long)left;
    right_magnitude = (right < 0L) ?
        (unsigned long)(-(right + 1L)) + 1UL : (unsigned long)right;
    remainder = left_magnitude % right_magnitude;
    *result = (left < 0L) ? -(long)remainder : (long)remainder;
    return 1;
}

static int value_compare(const B32_VALUE *left, const B32_VALUE *right,
                         int *comparison)
{
    unsigned long common;
    int result;

    if ((left->type == B32_TYPE_INTEGER || left->type == B32_TYPE_DOUBLE) &&
        (right->type == B32_TYPE_INTEGER || right->type == B32_TYPE_DOUBLE)) {
        double left_number;
        double right_number;

        left_number = (left->type == B32_TYPE_DOUBLE) ?
                      left->real : (double)left->integer;
        right_number = (right->type == B32_TYPE_DOUBLE) ?
                       right->real : (double)right->integer;
        *comparison = (left_number < right_number) ? -1 :
                      (left_number > right_number) ? 1 : 0;
        return 1;
    }
    if (left->type != B32_TYPE_STRING || right->type != B32_TYPE_STRING) {
        return 0;
    }
    common = (left->string_length < right->string_length) ?
             left->string_length : right->string_length;
    result = (common > 0UL) ?
             memcmp(left->string, right->string, (size_t)common) : 0;
    if (result < 0) {
        *comparison = -1;
    } else if (result > 0) {
        *comparison = 1;
    } else if (left->string_length < right->string_length) {
        *comparison = -1;
    } else if (left->string_length > right->string_length) {
        *comparison = 1;
    } else {
        *comparison = 0;
    }
    return 1;
}

static int vm_binary_arithmetic(B32_VM *vm, B32_OPCODE opcode,
                                unsigned long instruction_pc)
{
    B32_VALUE left;
    B32_VALUE right;
    B32_VALUE result_value;
    long result;
    long base;
    long exponent;
    long factor;
    unsigned long length;
    char *joined;

    if (!stack_binary_values(vm, &left, &right, instruction_pc)) {
        return 0;
    }
    b32_value_init(&result_value);
    if (opcode == BC_ADD && left.type == B32_TYPE_STRING &&
        right.type == B32_TYPE_STRING) {
        if (right.string_length > (unsigned long)(~0UL) -
                                   left.string_length - 1UL) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        } else {
            length = left.string_length + right.string_length;
            joined = (char *)b32_memory_alloc(length + 1UL);
            if (joined == (char *)0) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            } else {
                if (left.string_length > 0UL) {
                    memcpy(joined, left.string,
                           (size_t)left.string_length);
                }
                if (right.string_length > 0UL) {
                    memcpy(joined + left.string_length, right.string,
                           (size_t)right.string_length);
                }
                joined[length] = '\0';
                b32_value_set_string(&result_value, joined, length);
                b32_memory_free(joined);
                (void)push_value(vm, &result_value, instruction_pc);
            }
        }
    } else if ((left.type == B32_TYPE_DOUBLE ||
                right.type == B32_TYPE_DOUBLE)) {
        double left_real;
        double right_real;
        double real_result;
        double real_power;

        if ((left.type != B32_TYPE_INTEGER && left.type != B32_TYPE_DOUBLE) ||
            (right.type != B32_TYPE_INTEGER && right.type != B32_TYPE_DOUBLE)) {
            vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        } else {
            left_real = (left.type == B32_TYPE_DOUBLE) ?
                        left.real : (double)left.integer;
            right_real = (right.type == B32_TYPE_DOUBLE) ?
                         right.real : (double)right.integer;
            if (opcode == BC_ADD) {
                real_result = left_real + right_real;
                (void)push_double(vm, real_result, instruction_pc);
            } else if (opcode == BC_SUBTRACT) {
                real_result = left_real - right_real;
                (void)push_double(vm, real_result, instruction_pc);
            } else if (opcode == BC_MULTIPLY) {
                real_result = left_real * right_real;
                (void)push_double(vm, real_result, instruction_pc);
            } else if (opcode == BC_DIVIDE) {
                if (right_real == 0.0) {
                    vm_fail(vm, VM_ERROR_DIVISION_BY_ZERO, instruction_pc);
                } else {
                    real_result = left_real / right_real;
                    (void)push_double(vm, real_result, instruction_pc);
                }
            } else if (opcode == BC_POWER) {
                if (left_real == 0.0 && right_real < 0.0) {
                    vm_fail(vm, VM_ERROR_DIVISION_BY_ZERO, instruction_pc);
                } else {
                    errno = 0;
                    real_power = pow(left_real, right_real);
                    if (errno == EDOM || errno == ERANGE ||
                        real_power != real_power || real_power > DBL_MAX ||
                        real_power < -DBL_MAX) {
                        vm_fail(vm, VM_ERROR_DOUBLE_RANGE,
                                instruction_pc);
                    } else {
                        (void)push_double(vm, real_power, instruction_pc);
                    }
                }
            } else {
                vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
            }
        }
    } else if (left.type != B32_TYPE_INTEGER ||
               right.type != B32_TYPE_INTEGER) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
    } else {
        if (opcode == BC_ADD) {
            if (!checked_add(left.integer, right.integer, &result)) {
                vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
            } else {
                (void)push_integer(vm, result, instruction_pc);
            }
        } else if (opcode == BC_SUBTRACT) {
            if (!checked_subtract(left.integer, right.integer, &result)) {
                vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
            } else {
                (void)push_integer(vm, result, instruction_pc);
            }
        } else if (opcode == BC_MULTIPLY) {
            if (!checked_multiply(left.integer, right.integer, &result)) {
                vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
            } else {
                (void)push_integer(vm, result, instruction_pc);
            }
        } else if (opcode == BC_DIVIDE) {
            if (right.integer == 0L) {
                vm_fail(vm, VM_ERROR_DIVISION_BY_ZERO, instruction_pc);
            } else if (!checked_divide(left.integer, right.integer, &result)) {
                vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
            } else {
                (void)push_integer(vm, result, instruction_pc);
            }
        } else if (opcode == BC_MODULO) {
            if (right.integer == 0L) {
                vm_fail(vm, VM_ERROR_DIVISION_BY_ZERO, instruction_pc);
            } else if (checked_modulo(left.integer, right.integer, &result)) {
                (void)push_integer(vm, result, instruction_pc);
            }
        } else if (opcode == BC_POWER) {
            if (right.integer < 0L) {
                vm_fail(vm, VM_ERROR_NEGATIVE_EXPONENT, instruction_pc);
            } else {
                base = left.integer;
                exponent = right.integer;
                factor = base;
                result = 1L;
                while (exponent > 0L && vm->error == VM_ERROR_NONE) {
                    if ((exponent % 2L) != 0L &&
                        !checked_multiply(result, factor, &result)) {
                        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW,
                                instruction_pc);
                        break;
                    }
                    exponent /= 2L;
                    if (exponent > 0L &&
                        !checked_multiply(factor, factor, &factor)) {
                        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW,
                                instruction_pc);
                        break;
                    }
                }
                if (vm->error == VM_ERROR_NONE) {
                    (void)push_integer(vm, result, instruction_pc);
                }
            }
        } else {
            vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        }
    }
    b32_value_destroy(&left);
    b32_value_destroy(&right);
    b32_value_destroy(&result_value);
    return vm->error == VM_ERROR_NONE;
}

static int vm_binary_logic(B32_VM *vm, B32_OPCODE opcode,
                           unsigned long instruction_pc)
{
    B32_VALUE left;
    B32_VALUE right;
    long result;
    int left_true;
    int right_true;

    if (!stack_binary_values(vm, &left, &right, instruction_pc)) {
        return 0;
    }
    if (left.type != B32_TYPE_INTEGER || right.type != B32_TYPE_INTEGER) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
    } else {
        left_true = (left.integer != 0L);
        right_true = (right.integer != 0L);
        if (opcode == BC_LOGICAL_AND) {
            result = (left_true && right_true) ? -1L : 0L;
        } else if (opcode == BC_LOGICAL_OR) {
            result = (left_true || right_true) ? -1L : 0L;
        } else {
            result = (left_true != right_true) ? -1L : 0L;
        }
        (void)push_integer(vm, result, instruction_pc);
    }
    b32_value_destroy(&left);
    b32_value_destroy(&right);
    return vm->error == VM_ERROR_NONE;
}

static int vm_compare(B32_VM *vm, B32_OPCODE opcode,
                      unsigned long instruction_pc)
{
    B32_VALUE left;
    B32_VALUE right;
    int comparison;
    long result;

    if (!stack_binary_values(vm, &left, &right, instruction_pc)) {
        return 0;
    }
    if (!value_compare(&left, &right, &comparison)) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
    } else {
        if (opcode == BC_EQUAL) {
            result = (comparison == 0) ? -1L : 0L;
        } else if (opcode == BC_NOT_EQUAL) {
            result = (comparison != 0) ? -1L : 0L;
        } else if (opcode == BC_LESS) {
            result = (comparison < 0) ? -1L : 0L;
        } else if (opcode == BC_GREATER) {
            result = (comparison > 0) ? -1L : 0L;
        } else if (opcode == BC_LESS_EQUAL) {
            result = (comparison <= 0) ? -1L : 0L;
        } else {
            result = (comparison >= 0) ? -1L : 0L;
        }
        (void)push_integer(vm, result, instruction_pc);
    }
    b32_value_destroy(&left);
    b32_value_destroy(&right);
    return vm->error == VM_ERROR_NONE;
}

static int vm_push_string_literal(B32_VM *vm,
                                  const B32_INSTRUCTION *instruction,
                                  unsigned long instruction_pc)
{
    unsigned long i;
    unsigned long end;
    unsigned long output_length;
    char *decoded;
    B32_VALUE value;
    int ok;

    if (instruction->text == (char *)0 || instruction->text_length < 2UL ||
        instruction->text[0] != '"' ||
        instruction->text[instruction->text_length - 1UL] != '"') {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    end = instruction->text_length - 1UL;
    decoded = (char *)b32_memory_alloc(end);
    if (decoded == (char *)0) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    output_length = 0UL;
    i = 1UL;
    while (i < end) {
        if (instruction->text[i] == '"' && i + 1UL < end &&
            instruction->text[i + 1UL] == '"') {
            decoded[output_length++] = '"';
            i += 2UL;
        } else {
            decoded[output_length++] = instruction->text[i++];
        }
    }
    b32_value_init(&value);
    ok = b32_value_set_string(&value, decoded, output_length);
    b32_memory_free(decoded);
    if (!ok) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    ok = push_value(vm, &value, instruction_pc);
    b32_value_destroy(&value);
    return ok;
}

static int vm_find_global(B32_VM *vm, const char *name,
                          unsigned long name_length, unsigned long *index)
{
    unsigned long i;

    for (i = 0UL; i < vm->global_count; i++) {
        if (ascii_equal(vm->globals[i].name, vm->globals[i].name_length,
                        name, name_length)) {
            *index = i;
            return 1;
        }
    }
    return 0;
}

static int vm_reserve_globals(B32_VM *vm, unsigned long needed)
{
    B32_VM_VARIABLE *variables;
    unsigned long capacity;

    if (needed <= vm->global_capacity) {
        return 1;
    }
    capacity = (vm->global_capacity == 0UL) ? 16UL : vm->global_capacity;
    while (capacity < needed) {
        if (capacity > (unsigned long)(~0UL) / 2UL) {
            return 0;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) /
                   (unsigned long)sizeof(B32_VM_VARIABLE)) {
        return 0;
    }
    variables = (B32_VM_VARIABLE *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_VM_VARIABLE));
    if (variables == (B32_VM_VARIABLE *)0) {
        return 0;
    }
    memset(variables, 0, (size_t)(capacity * sizeof(B32_VM_VARIABLE)));
    if (vm->global_count > 0UL) {
        memcpy(variables, vm->globals,
               (size_t)(vm->global_count * sizeof(B32_VM_VARIABLE)));
    }
    b32_memory_free(vm->globals);
    vm->globals = variables;
    vm->global_capacity = capacity;
    return 1;
}

static int vm_get_or_create_global(B32_VM *vm, const char *name,
                                   unsigned long name_length,
                                   B32_VALUE_TYPE type,
                                   unsigned long *index)
{
    B32_VM_VARIABLE *variable;
    char *copy;

    if (vm_find_global(vm, name, name_length, index)) {
        return !vm->globals[*index].is_array;
    }
    if (!vm_reserve_globals(vm, vm->global_count + 1UL)) {
        return 0;
    }
    copy = vm_copy_text(name, name_length);
    if (copy == (char *)0) {
        return 0;
    }
    *index = vm->global_count++;
    variable = &vm->globals[*index];
    memset(variable, 0, sizeof(B32_VM_VARIABLE));
    variable->name = copy;
    variable->name_length = name_length;
    variable->declared = 1;
    b32_value_init(&variable->value);
    if (type == B32_TYPE_STRING) {
        if (!b32_value_set_string(&variable->value, "", 0UL)) {
            b32_memory_free(copy);
            vm->global_count--;
            return 0;
        }
    } else if (type == B32_TYPE_DOUBLE) {
        b32_value_set_double(&variable->value, 0.0);
    } else {
        b32_value_set_integer(&variable->value, 0L);
    }
    return 1;
}

static int vm_store_global(B32_VM *vm, const char *name,
                           unsigned long name_length,
                           const B32_VALUE *value,
                           unsigned long instruction_pc)
{
    unsigned long index;
    B32_VM_VARIABLE *variable;

    if (!vm_get_or_create_global(vm, name, name_length, value->type, &index)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    variable = &vm->globals[index];
    if (variable->is_array ||
        (variable->value.type != value->type &&
         !(variable->value.type == B32_TYPE_DOUBLE &&
           value->type == B32_TYPE_INTEGER))) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    if (variable->value.type == B32_TYPE_DOUBLE &&
        value->type == B32_TYPE_INTEGER) {
        b32_value_set_double(&variable->value, (double)value->integer);
    } else if (!b32_value_copy(&variable->value, value)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    return 1;
}

static int vm_load_global(B32_VM *vm, const char *name,
                          unsigned long name_length,
                          unsigned long instruction_pc)
{
    unsigned long index;

    if (!vm_find_global(vm, name, name_length, &index)) {
        if (!vm_get_or_create_global(vm, name, name_length,
                                     vm_type_from_name(name, name_length),
                                     &index)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
    }
    if (vm->globals[index].is_array) {
        vm_fail(vm, VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    return push_value(vm, &vm->globals[index].value, instruction_pc);
}

static int vm_reserve_gosub(B32_VM *vm, unsigned long needed)
{
    B32_VM_GOSUB_RETURN *items;
    unsigned long capacity;

    if (needed <= vm->gosub_capacity) {
        return 1;
    }
    capacity = (vm->gosub_capacity == 0UL) ? 16UL : vm->gosub_capacity;
    while (capacity < needed) {
        if (capacity > (unsigned long)(~0UL) / 2UL) {
            return 0;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) /
                   (unsigned long)sizeof(B32_VM_GOSUB_RETURN)) {
        return 0;
    }
    items = (B32_VM_GOSUB_RETURN *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_VM_GOSUB_RETURN));
    if (items == (B32_VM_GOSUB_RETURN *)0) {
        return 0;
    }
    if (vm->gosub_count > 0UL) {
        memcpy(items, vm->gosub_returns,
               (size_t)(vm->gosub_count * sizeof(B32_VM_GOSUB_RETURN)));
    }
    b32_memory_free(vm->gosub_returns);
    vm->gosub_returns = items;
    vm->gosub_capacity = capacity;
    return 1;
}

static int vm_reserve_call_frames(B32_VM *vm, unsigned long needed)
{
    B32_VM_CALL_FRAME *items;
    unsigned long capacity;

    if (needed <= vm->call_capacity) {
        return 1;
    }
    capacity = (vm->call_capacity == 0UL) ? 16UL : vm->call_capacity;
    while (capacity < needed) {
        if (capacity > (unsigned long)(~0UL) / 2UL) {
            return 0;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) /
                   (unsigned long)sizeof(B32_VM_CALL_FRAME)) {
        return 0;
    }
    items = (B32_VM_CALL_FRAME *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_VM_CALL_FRAME));
    if (items == (B32_VM_CALL_FRAME *)0) {
        return 0;
    }
    memset(items, 0, (size_t)(capacity * sizeof(B32_VM_CALL_FRAME)));
    if (vm->call_depth > 0UL) {
        memcpy(items, vm->call_frames,
               (size_t)(vm->call_depth * sizeof(B32_VM_CALL_FRAME)));
    }
    b32_memory_free(vm->call_frames);
    vm->call_frames = items;
    vm->call_capacity = capacity;
    return 1;
}

static void vm_frame_destroy(B32_VM_CALL_FRAME *frame)
{
    unsigned long i;

    if (frame == (B32_VM_CALL_FRAME *)0) {
        return;
    }
    for (i = 0UL; i < frame->local_count; i++) {
        b32_memory_free(frame->locals[i].name);
        b32_value_destroy(&frame->locals[i].value);
        b32_array_release(frame->locals[i].array);
    }
    b32_memory_free(frame->locals);
    for (i = 0UL; i < frame->temporary_count; i++) {
        b32_value_destroy(&frame->temporaries[i]);
    }
    b32_memory_free(frame->temporaries);
    vm_error_context_clear(&frame->caller_error_context);
    vm_values_destroy(frame->caller_statement_stack,
                      frame->caller_statement_stack_count);
    memset(frame, 0, sizeof(B32_VM_CALL_FRAME));
}

static int vm_capture_statement(B32_VM *vm,
                                const B32_INSTRUCTION *instruction,
                                unsigned long instruction_pc)
{
    B32_VALUE *copy;
    unsigned long count;

    if (vm->handling_error || !vm->error_context.enabled) {
        return 1;
    }
    count = vm->stack.count;
    copy = (B32_VALUE *)0;
    if (!vm_values_clone(&copy, &count, vm->stack.items,
                         vm->stack.count)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm_values_destroy(vm->statement_stack, vm->statement_stack_count);
    vm->statement_stack = copy;
    vm->statement_stack_count = count;
    vm->statement_start_pc = instruction_pc;
    vm->statement_id = instruction->statement_id;
    vm->statement_valid = 1;
    return 1;
}

static int vm_set_error_handler(B32_VM *vm, unsigned long target_pc,
                                unsigned long instruction_pc)
{
    B32_VM_ERROR_CONTEXT replacement;

    memset(&replacement, 0, sizeof(replacement));
    replacement.enabled = 1;
    replacement.target_pc = target_pc;
    replacement.call_depth = vm->call_depth;
    if (!vm_values_clone(&replacement.stack_values,
                         &replacement.stack_count,
                         vm->stack.items, vm->stack.count)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm_error_context_clear(&vm->error_context);
    vm->error_context = replacement;
    return 1;
}

static int vm_try_error_handler(B32_VM *vm, B32_VM_ERROR error,
                                unsigned long instruction_pc)
{
    unsigned long frame_count;
    unsigned long gosub_base;
    unsigned long gosub_count;
    B32_VM_CALL_FRAME *saved_frames;
    B32_VM_GOSUB_RETURN *saved_gosubs;
    B32_VALUE *saved_stack;
    unsigned long saved_stack_count;

    if (vm == (B32_VM *)0 || !vm_error_is_recoverable(error) ||
        vm->handling_error || !vm->error_context.enabled ||
        vm->error_context.target_pc >= vm->bytecode->instruction_count ||
        vm->error_context.call_depth > vm->call_depth ||
        !vm->statement_valid) {
        return 0;
    }

    if (!vm_values_clone(&saved_stack, &saved_stack_count,
                         vm->statement_stack,
                         vm->statement_stack_count)) {
        vm->error = VM_ERROR_OUT_OF_MEMORY;
        vm->status = VM_STATUS_ERROR;
        return 0;
    }

    frame_count = vm->call_depth - vm->error_context.call_depth;
    saved_frames = (B32_VM_CALL_FRAME *)0;
    if (frame_count > 0UL) {
        if (frame_count > (unsigned long)(~0UL) /
                          (unsigned long)sizeof(B32_VM_CALL_FRAME)) {
            vm_values_destroy(saved_stack, saved_stack_count);
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return 0;
        }
        saved_frames = (B32_VM_CALL_FRAME *)b32_memory_alloc(
            frame_count * (unsigned long)sizeof(B32_VM_CALL_FRAME));
        if (saved_frames == (B32_VM_CALL_FRAME *)0) {
            vm_values_destroy(saved_stack, saved_stack_count);
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return 0;
        }
    }

    gosub_base = 0UL;
    while (gosub_base < vm->gosub_count &&
           vm->gosub_returns[gosub_base].call_depth <=
               vm->error_context.call_depth) {
        gosub_base++;
    }
    gosub_count = vm->gosub_count - gosub_base;
    saved_gosubs = (B32_VM_GOSUB_RETURN *)0;
    if (gosub_count > 0UL) {
        if (gosub_count > (unsigned long)(~0UL) /
                          (unsigned long)sizeof(B32_VM_GOSUB_RETURN)) {
            b32_memory_free(saved_frames);
            vm_values_destroy(saved_stack, saved_stack_count);
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return 0;
        }
        saved_gosubs = (B32_VM_GOSUB_RETURN *)b32_memory_alloc(
            gosub_count * (unsigned long)sizeof(B32_VM_GOSUB_RETURN));
        if (saved_gosubs == (B32_VM_GOSUB_RETURN *)0) {
            b32_memory_free(saved_frames);
            vm_values_destroy(saved_stack, saved_stack_count);
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return 0;
        }
    }

    if (frame_count > 0UL) {
        memcpy(saved_frames,
               &vm->call_frames[vm->error_context.call_depth],
               (size_t)(frame_count * sizeof(B32_VM_CALL_FRAME)));
        memset(&vm->call_frames[vm->error_context.call_depth], 0,
               (size_t)(frame_count * sizeof(B32_VM_CALL_FRAME)));
    }
    if (gosub_count > 0UL) {
        memcpy(saved_gosubs, &vm->gosub_returns[gosub_base],
               (size_t)(gosub_count * sizeof(B32_VM_GOSUB_RETURN)));
    }

    vm->suspended_frames = saved_frames;
    vm->suspended_frame_count = frame_count;
    vm->suspended_gosubs = saved_gosubs;
    vm->suspended_gosub_count = gosub_count;
    vm->suspended_gosub_base = gosub_base;
    vm->call_depth = vm->error_context.call_depth;
    vm->gosub_count = gosub_base;

    vm_values_destroy(vm->resume_stack, vm->resume_stack_count);
    vm->resume_stack = saved_stack;
    vm->resume_stack_count = saved_stack_count;
    vm->resume_statement_pc = vm->statement_start_pc;
    vm->resume_statement_id = vm->statement_id;
    vm->resume_error_pc = instruction_pc;
    vm->last_error = error;

    if (!vm_stack_replace(vm, vm->error_context.stack_values,
                          vm->error_context.stack_count)) {
        vm->error = VM_ERROR_OUT_OF_MEMORY;
        vm->status = VM_STATUS_ERROR;
        return 0;
    }
    vm->handling_error = 1;
    vm->pc = vm->error_context.target_pc;
    vm->error = VM_ERROR_NONE;
    vm->status = VM_STATUS_RUNNING;
    return 1;
}

static int vm_resume_error(B32_VM *vm, int mode, unsigned long target_pc,
                           unsigned long instruction_pc)
{
    unsigned long i;
    unsigned long resume_pc;

    if (!vm->handling_error) {
        vm_fail(vm, VM_ERROR_RESUME_WITHOUT_ERROR, instruction_pc);
        return 0;
    }
    if (vm->call_depth != vm->error_context.call_depth ||
        vm->gosub_count != vm->suspended_gosub_base) {
        vm_fail(vm, VM_ERROR_INVALID_ERROR_HANDLER_STATE, instruction_pc);
        return 0;
    }

    if (mode == 0) {
        resume_pc = vm->resume_statement_pc;
    } else if (mode == 1) {
        resume_pc = vm->bytecode->instruction_count;
        for (i = vm->resume_error_pc + 1UL;
             i < vm->bytecode->instruction_count; i++) {
            if (vm->bytecode->instructions[i].opcode == BC_STATEMENT_END &&
                vm->bytecode->instructions[i].statement_id ==
                    vm->resume_statement_id) {
                resume_pc = i + 1UL;
                break;
            }
        }
        if (resume_pc >= vm->bytecode->instruction_count) {
            vm_fail(vm, VM_ERROR_INVALID_ERROR_HANDLER_STATE,
                    instruction_pc);
            return 0;
        }
    } else {
        resume_pc = target_pc;
    }
    if (resume_pc >= vm->bytecode->instruction_count) {
        vm_fail(vm, VM_ERROR_INVALID_ERROR_HANDLER_STATE, instruction_pc);
        return 0;
    }

    if (vm->suspended_frame_count > 0UL) {
        memcpy(&vm->call_frames[vm->call_depth], vm->suspended_frames,
               (size_t)(vm->suspended_frame_count *
                        sizeof(B32_VM_CALL_FRAME)));
        memset(vm->suspended_frames, 0,
               (size_t)(vm->suspended_frame_count *
                        sizeof(B32_VM_CALL_FRAME)));
        vm->call_depth += vm->suspended_frame_count;
    }
    b32_memory_free(vm->suspended_frames);
    vm->suspended_frames = (B32_VM_CALL_FRAME *)0;
    vm->suspended_frame_count = 0UL;

    if (vm->suspended_gosub_count > 0UL) {
        memcpy(&vm->gosub_returns[vm->gosub_count], vm->suspended_gosubs,
               (size_t)(vm->suspended_gosub_count *
                        sizeof(B32_VM_GOSUB_RETURN)));
        vm->gosub_count += vm->suspended_gosub_count;
    }
    b32_memory_free(vm->suspended_gosubs);
    vm->suspended_gosubs = (B32_VM_GOSUB_RETURN *)0;
    vm->suspended_gosub_count = 0UL;

    if (!vm_stack_replace(vm, vm->resume_stack,
                          vm->resume_stack_count)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm_values_destroy(vm->resume_stack, vm->resume_stack_count);
    vm->resume_stack = (B32_VALUE *)0;
    vm->resume_stack_count = 0UL;

    vm_values_destroy(vm->statement_stack, vm->statement_stack_count);
    vm->statement_stack = (B32_VALUE *)0;
    vm->statement_stack_count = 0UL;
    vm->statement_valid = 0;
    vm->handling_error = 0;
    vm->error = VM_ERROR_NONE;
    vm->status = VM_STATUS_RUNNING;
    vm->pc = resume_pc;
    return 1;
}

static int vm_find_local(B32_VM_CALL_FRAME *frame, const char *name,
                         unsigned long name_length, unsigned long *index)
{
    unsigned long i;

    for (i = 0UL; i < frame->local_count; i++) {
        if (ascii_equal(frame->locals[i].name,
                        frame->locals[i].name_length,
                        name, name_length)) {
            *index = i;
            return 1;
        }
    }
    return 0;
}

static int vm_reserve_locals(B32_VM_CALL_FRAME *frame,
                             unsigned long needed)
{
    B32_VM_VARIABLE *items;
    unsigned long capacity;

    if (needed <= frame->local_capacity) {
        return 1;
    }
    capacity = (frame->local_capacity == 0UL) ? 8UL : frame->local_capacity;
    while (capacity < needed) {
        if (capacity > (unsigned long)(~0UL) / 2UL) {
            return 0;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) /
                   (unsigned long)sizeof(B32_VM_VARIABLE)) {
        return 0;
    }
    items = (B32_VM_VARIABLE *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_VM_VARIABLE));
    if (items == (B32_VM_VARIABLE *)0) {
        return 0;
    }
    memset(items, 0, (size_t)(capacity * sizeof(B32_VM_VARIABLE)));
    if (frame->local_count > 0UL) {
        memcpy(items, frame->locals,
               (size_t)(frame->local_count * sizeof(B32_VM_VARIABLE)));
    }
    b32_memory_free(frame->locals);
    frame->locals = items;
    frame->local_capacity = capacity;
    return 1;
}

static int vm_get_or_create_local(B32_VM_CALL_FRAME *frame,
                                  const char *name,
                                  unsigned long name_length,
                                  B32_VALUE_TYPE type,
                                  unsigned long *index)
{
    B32_VM_VARIABLE *variable;
    char *copy;

    if (vm_find_local(frame, name, name_length, index)) {
        return !frame->locals[*index].is_array &&
               frame->locals[*index].value.type == type;
    }
    if (!vm_reserve_locals(frame, frame->local_count + 1UL)) {
        return 0;
    }
    copy = vm_copy_text(name, name_length);
    if (copy == (char *)0) {
        return 0;
    }
    *index = frame->local_count++;
    variable = &frame->locals[*index];
    memset(variable, 0, sizeof(B32_VM_VARIABLE));
    variable->name = copy;
    variable->name_length = name_length;
    variable->declared = 1;
    b32_value_init(&variable->value);
    if (type == B32_TYPE_STRING) {
        if (!b32_value_set_string(&variable->value, "", 0UL)) {
            b32_memory_free(copy);
            frame->local_count--;
            return 0;
        }
    } else if (type == B32_TYPE_INTEGER) {
        b32_value_set_integer(&variable->value, 0L);
    } else if (type == B32_TYPE_DOUBLE) {
        b32_value_set_double(&variable->value, 0.0);
    } else {
        b32_memory_free(copy);
        frame->local_count--;
        return 0;
    }
    return 1;
}

static int vm_store_local(B32_VM *vm, const char *name,
                          unsigned long name_length,
                          const B32_VALUE *value,
                          unsigned long instruction_pc)
{
    unsigned long index;
    B32_VM_CALL_FRAME *frame;

    if (vm->call_depth == 0UL) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    if (!vm_find_local(frame, name, name_length, &index) &&
        !vm_get_or_create_local(frame, name, name_length, value->type,
                                &index)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    if (frame->locals[index].is_array ||
        (frame->locals[index].value.type != value->type &&
         !(frame->locals[index].value.type == B32_TYPE_DOUBLE &&
           value->type == B32_TYPE_INTEGER))) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    if (frame->locals[index].value.type == B32_TYPE_DOUBLE &&
        value->type == B32_TYPE_INTEGER) {
        b32_value_set_double(&frame->locals[index].value,
                             (double)value->integer);
    } else if (!b32_value_copy(&frame->locals[index].value, value)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    return 1;
}

static int vm_load_local(B32_VM *vm, const char *name,
                         unsigned long name_length,
                         unsigned long instruction_pc)
{
    unsigned long index;
    B32_VM_CALL_FRAME *frame;

    if (vm->call_depth == 0UL) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    if (!vm_find_local(frame, name, name_length, &index)) {
        if (!vm_get_or_create_local(frame, name, name_length,
                                    vm_type_from_name(name, name_length),
                                    &index)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
    }
    if (frame->locals[index].is_array) {
        vm_fail(vm, VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    return push_value(vm, &frame->locals[index].value, instruction_pc);
}

static int vm_bind_local_array(B32_VM_CALL_FRAME *frame,
                               const char *name,
                               unsigned long name_length,
                               B32_ARRAY *array,
                               unsigned long *index)
{
    B32_VM_VARIABLE *variable;
    char *copy;

    if (frame == (B32_VM_CALL_FRAME *)0 || array == (B32_ARRAY *)0 ||
        vm_find_local(frame, name, name_length, index)) {
        return 0;
    }
    if (!vm_reserve_locals(frame, frame->local_count + 1UL)) {
        return 0;
    }
    copy = vm_copy_text(name, name_length);
    if (copy == (char *)0) {
        return 0;
    }
    *index = frame->local_count++;
    variable = &frame->locals[*index];
    memset(variable, 0, sizeof(B32_VM_VARIABLE));
    variable->name = copy;
    variable->name_length = name_length;
    variable->declared = 1;
    variable->is_array = 1;
    variable->array = array;
    if (!b32_array_retain(array)) {
        b32_memory_free(copy);
        memset(variable, 0, sizeof(B32_VM_VARIABLE));
        frame->local_count--;
        return 0;
    }
    b32_value_init(&variable->value);
    return 1;
}

static int vm_declare_array(B32_VM *vm, const char *name,
                            unsigned long name_length,
                            unsigned long storage,
                            B32_VALUE_TYPE element_type,
                            unsigned long upper_bound,
                            long lower_bound,
                            unsigned long instruction_pc)
{
    B32_VM_VARIABLE *variable;
    B32_ARRAY *array;
    unsigned long index;
    B32_VM_CALL_FRAME *frame;
    char *copy;

    if (name == (const char *)0 ||
        (storage != B32_STORAGE_GLOBAL && storage != B32_STORAGE_LOCAL) ||
        (element_type != B32_TYPE_INTEGER &&
         element_type != B32_TYPE_DOUBLE &&
         element_type != B32_TYPE_STRING)) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    if (storage == B32_STORAGE_GLOBAL) {
        if (vm_find_global(vm, name, name_length, &index)) {
            vm_fail(vm, vm->globals[index].is_array ? VM_ERROR_INVALID_BYTECODE :
                    VM_ERROR_NOT_ARRAY, instruction_pc);
            return 0;
        }
        if (!vm_reserve_globals(vm, vm->global_count + 1UL)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        copy = vm_copy_text(name, name_length);
        if (copy == (char *)0) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        array = b32_array_create_bounds(element_type, lower_bound, (long)upper_bound);
        if (array == (B32_ARRAY *)0) {
            b32_memory_free(copy);
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        index = vm->global_count++;
        variable = &vm->globals[index];
        memset(variable, 0, sizeof(B32_VM_VARIABLE));
        variable->name = copy;
        variable->name_length = name_length;
        variable->declared = 1;
        variable->is_array = 1;
        variable->array = array;
        b32_value_init(&variable->value);
        return 1;
    }
    if (vm->call_depth == 0UL) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    if (vm_find_local(frame, name, name_length, &index)) {
        vm_fail(vm, frame->locals[index].is_array ? VM_ERROR_INVALID_BYTECODE :
                VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    array = b32_array_create_bounds(element_type, lower_bound, (long)upper_bound);
    if (array == (B32_ARRAY *)0) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    if (!vm_reserve_locals(frame, frame->local_count + 1UL)) {
        b32_array_release(array);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    copy = vm_copy_text(name, name_length);
    if (copy == (char *)0) {
        b32_array_release(array);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    index = frame->local_count++;
    variable = &frame->locals[index];
    memset(variable, 0, sizeof(B32_VM_VARIABLE));
    variable->name = copy;
    variable->name_length = name_length;
    variable->declared = 1;
    variable->is_array = 1;
    variable->array = array;
    b32_value_init(&variable->value);
    return 1;
}

static B32_ARRAY *vm_find_array(B32_VM *vm, unsigned long storage,
                                const char *name,
                                unsigned long name_length)
{
    unsigned long index;

    if (storage == B32_STORAGE_GLOBAL) {
        if (vm_find_global(vm, name, name_length, &index) &&
            vm->globals[index].is_array) {
            return vm->globals[index].array;
        }
        return (B32_ARRAY *)0;
    }
    if (storage == B32_STORAGE_LOCAL && vm->call_depth > 0UL) {
        B32_VM_CALL_FRAME *frame;
        frame = &vm->call_frames[vm->call_depth - 1UL];
        if (vm_find_local(frame, name, name_length, &index) &&
            frame->locals[index].is_array) {
            return frame->locals[index].array;
        }
    }
    return (B32_ARRAY *)0;
}

static int vm_push_array_reference(B32_VM *vm,
                                   const B32_INSTRUCTION *instruction,
                                   unsigned long instruction_pc)
{
    B32_ARRAY *array;
    B32_VALUE value;

    array = vm_find_array(vm, instruction->operand, instruction->text,
                          instruction->text_length);
    if (array == (B32_ARRAY *)0) {
        vm_fail(vm, VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    b32_value_init(&value);
    if (!b32_value_set_array_reference(&value, array)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    if (!push_value(vm, &value, instruction_pc)) {
        b32_value_destroy(&value);
        return 0;
    }
    b32_value_destroy(&value);
    return 1;
}

static int vm_load_array_element(B32_VM *vm,
                                 const B32_INSTRUCTION *instruction,
                                 unsigned long instruction_pc)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;
    B32_VALUE value;
    long index;
    int ok;

    if (!pop_integer(vm, &index, instruction_pc)) {
        return 0;
    }
    array = vm_find_array(vm, instruction->operand, instruction->text,
                          instruction->text_length);
    if (array == (B32_ARRAY *)0) {
        vm_fail(vm, VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    item = b32_array_get(array, index);
    if (item == (const B32_ARRAY_ITEM *)0) {
        vm_fail(vm, VM_ERROR_ARRAY_BOUNDS, instruction_pc);
        return 0;
    }
    b32_value_init(&value);
    if (array->element_type == B32_TYPE_INTEGER) {
        b32_value_set_integer(&value, item->integer);
        ok = 1;
    } else if (array->element_type == B32_TYPE_DOUBLE) {
        ok = b32_value_set_double(&value, item->real);
        ok = 1;
    } else {
        ok = b32_value_set_string(&value, item->string,
                                   item->string_length);
    }
    if (!ok) {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    ok = push_value(vm, &value, instruction_pc);
    b32_value_destroy(&value);
    return ok;
}

static int vm_store_array_element(B32_VM *vm,
                                  const B32_INSTRUCTION *instruction,
                                  unsigned long instruction_pc)
{
    B32_ARRAY *array;
    B32_VALUE value;
    long index;
    int ok;

    b32_value_init(&value);
    if (!pop_value(vm, &value, instruction_pc)) {
        return 0;
    }
    if (!pop_integer(vm, &index, instruction_pc)) {
        b32_value_destroy(&value);
        return 0;
    }
    array = vm_find_array(vm, instruction->operand, instruction->text,
                          instruction->text_length);
    if (array == (B32_ARRAY *)0) {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_NOT_ARRAY, instruction_pc);
        return 0;
    }
    if ((array->element_type == B32_TYPE_INTEGER &&
         value.type != B32_TYPE_INTEGER) ||
        (array->element_type == B32_TYPE_DOUBLE &&
         value.type != B32_TYPE_INTEGER && value.type != B32_TYPE_DOUBLE) ||
        (array->element_type == B32_TYPE_STRING &&
         value.type != B32_TYPE_STRING)) {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    if (array->element_type == B32_TYPE_INTEGER) {
        ok = b32_array_set_integer(array, index, value.integer);
    } else if (array->element_type == B32_TYPE_DOUBLE) {
        ok = b32_array_set_double(array, index,
            (value.type == B32_TYPE_DOUBLE) ? value.real :
                                               (double)value.integer);
    } else {
        ok = b32_array_set_string(array, index, value.string,
                                  value.string_length);
    }
    b32_value_destroy(&value);
    if (!ok) {
        vm_fail(vm, VM_ERROR_ARRAY_BOUNDS, instruction_pc);
        return 0;
    }
    return 1;
}

static B32_VALUE *vm_active_temporaries(B32_VM *vm,
                                        unsigned long *count)
{
    if (vm->call_depth > 0UL) {
        B32_VM_CALL_FRAME *frame;
        frame = &vm->call_frames[vm->call_depth - 1UL];
        *count = frame->temporary_count;
        return frame->temporaries;
    }
    *count = vm->temporary_count;
    return vm->temporaries;
}

static void vm_pop_call_frame(B32_VM *vm)
{
    B32_VM_CALL_FRAME *frame;
    B32_VM_ERROR_CONTEXT saved_context;
    B32_VALUE *saved_statement_stack;
    unsigned long saved_statement_count;
    unsigned long saved_statement_pc;
    unsigned long saved_statement_id;
    int saved_statement_valid;

    if (vm->call_depth == 0UL) {
        return;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    saved_context = frame->caller_error_context;
    memset(&frame->caller_error_context, 0,
           sizeof(frame->caller_error_context));
    saved_statement_stack = frame->caller_statement_stack;
    saved_statement_count = frame->caller_statement_stack_count;
    saved_statement_pc = frame->caller_statement_start_pc;
    saved_statement_id = frame->caller_statement_id;
    saved_statement_valid = frame->caller_statement_valid;
    frame->caller_statement_stack = (B32_VALUE *)0;
    frame->caller_statement_stack_count = 0UL;
    frame->caller_statement_valid = 0;
    vm_frame_destroy(frame);
    vm->call_depth--;

    vm_error_context_clear(&vm->error_context);
    vm->error_context = saved_context;
    vm_values_destroy(vm->statement_stack, vm->statement_stack_count);
    vm->statement_stack = saved_statement_stack;
    vm->statement_stack_count = saved_statement_count;
    vm->statement_start_pc = saved_statement_pc;
    vm->statement_id = saved_statement_id;
    vm->statement_valid = saved_statement_valid;
}

static int vm_call_procedure(B32_VM *vm,
                             const B32_INSTRUCTION *instruction,
                             unsigned long instruction_pc)
{
    const B32_PROCEDURE_INFO *procedure;
    B32_VM_CALL_FRAME frame;
    B32_VALUE *arguments;
    unsigned long argument_count;
    unsigned long i;
    unsigned long local_index;
    int expect_function;
    int ok;

    if (instruction->operand >= vm->bytecode->procedure_count) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    procedure = &vm->bytecode->procedures[instruction->operand];
    expect_function = (instruction->opcode == BC_CALL_FUNCTION);
    argument_count = instruction->auxiliary;
    if (procedure->is_function != expect_function ||
        argument_count != procedure->parameter_count ||
        procedure->entry >= vm->bytecode->instruction_count) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    if (vm->call_depth >= 1024UL) {
        vm_fail(vm, VM_ERROR_CALL_STACK_OVERFLOW, instruction_pc);
        return 0;
    }
    if (argument_count > 0UL) {
        if (argument_count > (unsigned long)(~0UL) /
                             (unsigned long)sizeof(B32_VALUE)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        arguments = (B32_VALUE *)b32_memory_alloc(
            argument_count * (unsigned long)sizeof(B32_VALUE));
        if (arguments == (B32_VALUE *)0) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        for (i = 0UL; i < argument_count; i++) {
            b32_value_init(&arguments[i]);
        }
        i = argument_count;
        while (i > 0UL) {
            i--;
            if (!pop_value(vm, &arguments[i], instruction_pc)) {
                unsigned long j;
                for (j = 0UL; j < argument_count; j++) {
                    b32_value_destroy(&arguments[j]);
                }
                b32_memory_free(arguments);
                return 0;
            }
        }
    } else {
        arguments = (B32_VALUE *)0;
    }

    memset(&frame, 0, sizeof(frame));
    frame.procedure_index = instruction->operand;
    frame.return_pc = vm->pc;
    frame.stack_base = vm->stack.count;
    frame.is_function = expect_function;
    frame.temporary_count = procedure->temporary_count;
    if (frame.temporary_count > 0UL) {
        if (frame.temporary_count > (unsigned long)(~0UL) /
                                    (unsigned long)sizeof(B32_VALUE)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            ok = 0;
        } else {
            frame.temporaries = (B32_VALUE *)b32_memory_alloc(
                frame.temporary_count * (unsigned long)sizeof(B32_VALUE));
            if (frame.temporaries == (B32_VALUE *)0) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                ok = 0;
            } else {
                for (i = 0UL; i < frame.temporary_count; i++) {
                    b32_value_init(&frame.temporaries[i]);
                    b32_value_set_integer(&frame.temporaries[i], 0L);
                }
                ok = 1;
            }
        }
    } else {
        ok = 1;
    }

    if (ok) {
        for (i = 0UL; i < argument_count; i++) {
            if (procedure->parameters[i].is_array) {
                if (arguments[i].type != B32_TYPE_ARRAY_REFERENCE ||
                    arguments[i].array_reference == (B32_ARRAY *)0 ||
                    arguments[i].array_reference->element_type !=
                        procedure->parameters[i].type ||
                    !vm_bind_local_array(&frame,
                        procedure->parameters[i].name,
                        procedure->parameters[i].name_length,
                        arguments[i].array_reference, &local_index)) {
                    vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
                    ok = 0;
                    break;
                }
            } else {
                B32_VALUE_TYPE parameter_type;
                parameter_type = procedure->parameters[i].type;
                if (arguments[i].type == B32_TYPE_ARRAY_REFERENCE ||
                    (arguments[i].type != parameter_type &&
                     parameter_type != B32_TYPE_DYNAMIC &&
                     !(parameter_type == B32_TYPE_DOUBLE &&
                       arguments[i].type == B32_TYPE_INTEGER))) {
                    vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
                    ok = 0;
                    break;
                }
                if (parameter_type == B32_TYPE_DYNAMIC) {
                    parameter_type = arguments[i].type;
                }
                if (!vm_get_or_create_local(&frame,
                        procedure->parameters[i].name,
                        procedure->parameters[i].name_length,
                        parameter_type, &local_index)) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                    ok = 0;
                    break;
                }
                if (parameter_type == B32_TYPE_DOUBLE &&
                    arguments[i].type == B32_TYPE_INTEGER) {
                    b32_value_set_double(&frame.locals[local_index].value,
                                         (double)arguments[i].integer);
                } else if (!b32_value_copy(&frame.locals[local_index].value,
                                           &arguments[i])) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                    ok = 0;
                    break;
                }
            }
        }
    }
    for (i = 0UL; i < argument_count; i++) {
        b32_value_destroy(&arguments[i]);
    }
    b32_memory_free(arguments);

    if (!ok) {
        vm_frame_destroy(&frame);
        return 0;
    }
    if (!vm_error_context_copy(&frame.caller_error_context,
                               &vm->error_context) ||
        !vm_values_clone(&frame.caller_statement_stack,
                         &frame.caller_statement_stack_count,
                         vm->statement_stack,
                         vm->statement_stack_count)) {
        vm_frame_destroy(&frame);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    frame.caller_statement_start_pc = vm->statement_start_pc;
    frame.caller_statement_id = vm->statement_id;
    frame.caller_statement_valid = vm->statement_valid;

    if (!vm_reserve_call_frames(vm, vm->call_depth + 1UL)) {
        vm_frame_destroy(&frame);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm->call_frames[vm->call_depth++] = frame;
    vm->pc = procedure->entry;
    return 1;
}

static int vm_return_from_procedure(B32_VM *vm, int function_return,
                                    unsigned long instruction_pc)
{
    B32_VALUE result;
    B32_VM_CALL_FRAME *frame;
    B32_PROCEDURE_INFO const *procedure;
    int has_result;

    if (vm->call_depth == 0UL) {
        vm_fail(vm, VM_ERROR_RETURN_MISMATCH, instruction_pc);
        return 0;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    if (frame->is_function != function_return) {
        vm_fail(vm, VM_ERROR_RETURN_MISMATCH, instruction_pc);
        return 0;
    }
    b32_value_init(&result);
    has_result = function_return;
    if (function_return) {
        if (!pop_value(vm, &result, instruction_pc)) {
            b32_value_destroy(&result);
            return 0;
        }
        procedure = &vm->bytecode->procedures[frame->procedure_index];
        if (result.type != procedure->return_type) {
            b32_value_destroy(&result);
            vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
            return 0;
        }
    }
    if (vm->stack.count != frame->stack_base) {
        b32_value_destroy(&result);
        vm_fail(vm, VM_ERROR_RETURN_MISMATCH, instruction_pc);
        return 0;
    }
    vm->pc = frame->return_pc;
    vm_pop_call_frame(vm);
    if (has_result) {
        (void)push_value(vm, &result, instruction_pc);
    }
    b32_value_destroy(&result);
    return vm->error == VM_ERROR_NONE;
}

static int vm_return_context(B32_VM *vm, unsigned long instruction_pc)
{
    B32_VM_CALL_FRAME *frame;
    B32_PROCEDURE_INFO const *procedure;
    unsigned long index;
    B32_VALUE result;
    int is_function;

    if (vm->gosub_count > 0UL &&
        vm->gosub_returns[vm->gosub_count - 1UL].call_depth ==
        vm->call_depth) {
        vm->pc = vm->gosub_returns[--vm->gosub_count].return_pc;
        return 1;
    }
    if (vm->call_depth == 0UL) {
        vm_fail(vm, VM_ERROR_RETURN_MISMATCH, instruction_pc);
        return 0;
    }
    frame = &vm->call_frames[vm->call_depth - 1UL];
    is_function = frame->is_function;
    if (!is_function) {
        return vm_return_from_procedure(vm, 0, instruction_pc);
    }
    procedure = &vm->bytecode->procedures[frame->procedure_index];
    if (!vm_find_local(frame, procedure->name, procedure->name_length,
                       &index)) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    b32_value_init(&result);
    if (!b32_value_copy(&result, &frame->locals[index].value)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    if (result.type != procedure->return_type ||
        vm->stack.count != frame->stack_base) {
        b32_value_destroy(&result);
        vm_fail(vm, VM_ERROR_RETURN_MISMATCH, instruction_pc);
        return 0;
    }
    vm->pc = frame->return_pc;
    vm_pop_call_frame(vm);
    (void)push_value(vm, &result, instruction_pc);
    b32_value_destroy(&result);
    return vm->error == VM_ERROR_NONE;
}

static B32_VM_FILE_CHANNEL *vm_file_channel(B32_VM *vm,
                                             unsigned long channel,
                                             unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;

    if (channel == 0UL || channel > B32_VM_MAX_FILE_CHANNELS) {
        vm_fail(vm, VM_ERROR_FILE_CHANNEL, instruction_pc);
        return (B32_VM_FILE_CHANNEL *)0;
    }
    entry = &vm->file_channels[channel - 1UL];
    if (!entry->is_open || entry->handle == (void *)0) {
        vm_fail(vm, VM_ERROR_FILE_CHANNEL, instruction_pc);
        return (B32_VM_FILE_CHANNEL *)0;
    }
    return entry;
}

static int vm_file_mode_can_read(B32_FS_MODE mode)
{
    return mode == B32_FS_MODE_INPUT || mode == B32_FS_MODE_BINARY;
}

static int vm_file_mode_can_write(B32_FS_MODE mode)
{
    return mode == B32_FS_MODE_OUTPUT || mode == B32_FS_MODE_APPEND ||
           mode == B32_FS_MODE_BINARY;
}

static int vm_file_write(B32_VM *vm, unsigned long channel,
                         const unsigned char *data, unsigned long length,
                         unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;

    entry = vm_file_channel(vm, channel, instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (!vm_file_mode_can_write(entry->mode)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    if (!b32_fs_write(&vm->filesystem, entry->handle, data, length)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    return 1;
}

static int vm_file_read_exact(B32_VM *vm, unsigned long channel,
                              unsigned char *data, unsigned long length,
                              unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;
    unsigned long offset;
    long count;

    entry = vm_file_channel(vm, channel, instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (!vm_file_mode_can_read(entry->mode)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    offset = 0UL;
    while (offset < length) {
        count = b32_fs_read(&vm->filesystem, entry->handle,
                            data + offset, length - offset);
        if (count < 0L) {
            vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
            return 0;
        }
        if (count == 0L) {
            vm_fail(vm, VM_ERROR_FILE_EOF, instruction_pc);
            return 0;
        }
        offset += (unsigned long)count;
    }
    return 1;
}

static int vm_open_file(B32_VM *vm, const B32_INSTRUCTION *instruction,
                        unsigned long instruction_pc)
{
    B32_VALUE filename;
    B32_FS_MODE mode;
    B32_VM_FILE_CHANNEL *entry;
    char *path;
    unsigned long i;
    int ok;

    if (instruction->operand == 0UL ||
        instruction->operand > B32_VM_MAX_FILE_CHANNELS) {
        vm_fail(vm, VM_ERROR_FILE_CHANNEL, instruction_pc);
        return 0;
    }
    entry = &vm->file_channels[instruction->operand - 1UL];
    if (entry->is_open) {
        vm_fail(vm, VM_ERROR_FILE_CHANNEL, instruction_pc);
        return 0;
    }
    switch ((TOKEN_TYPE)instruction->auxiliary) {
        case TOK_INPUT: mode = B32_FS_MODE_INPUT; break;
        case TOK_OUTPUT: mode = B32_FS_MODE_OUTPUT; break;
        case TOK_APPEND: mode = B32_FS_MODE_APPEND; break;
        case TOK_BINARY: mode = B32_FS_MODE_BINARY; break;
        default:
            vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
            return 0;
    }
    b32_value_init(&filename);
    if (!pop_value(vm, &filename, instruction_pc)) {
        return 0;
    }
    if (filename.type != B32_TYPE_STRING ||
        filename.string_length > (unsigned long)(~0UL) - 1UL) {
        b32_value_destroy(&filename);
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    for (i = 0UL; i < filename.string_length; i++) {
        if (filename.string[i] == '\0') {
            b32_value_destroy(&filename);
            vm_fail(vm, VM_ERROR_FILE_FORMAT, instruction_pc);
            return 0;
        }
    }
    path = (char *)b32_memory_alloc(filename.string_length + 1UL);
    if (path == (char *)0) {
        b32_value_destroy(&filename);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    if (filename.string_length > 0UL) {
        memcpy(path, filename.string, (size_t)filename.string_length);
    }
    path[filename.string_length] = '\0';
    ok = b32_fs_open(&vm->filesystem, path, mode, &entry->handle);
    b32_memory_free(path);
    b32_value_destroy(&filename);
    if (!ok || entry->handle == (void *)0) {
        entry->handle = (void *)0;
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    entry->mode = mode;
    entry->is_open = 1;
    entry->skip_lf = 0;
    return 1;
}

static int vm_close_file(B32_VM *vm, unsigned long channel,
                         unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;

    entry = vm_file_channel(vm, channel, instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (!b32_fs_close(&vm->filesystem, entry->handle)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    memset(entry, 0, sizeof(*entry));
    return 1;
}

static int vm_read_file_line(B32_VM *vm, unsigned long channel,
                             unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;
    unsigned char character;
    long count;

    entry = vm_file_channel(vm, channel, instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (!vm_file_mode_can_read(entry->mode)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    vm->input_length = 0UL;
    vm->input_offset = 0UL;
    for (;;) {
        count = b32_fs_read(&vm->filesystem, entry->handle, &character, 1UL);
        if (count < 0L) {
            vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
            return 0;
        }
        if (count == 0L) {
            if (vm->input_length == 0UL) {
                vm_fail(vm, VM_ERROR_FILE_EOF, instruction_pc);
                return 0;
            }
            break;
        }
        if (entry->skip_lf) {
            entry->skip_lf = 0;
            if (character == (unsigned char)'\n') {
                continue;
            }
        }
        if (character == (unsigned char)'\r') {
            entry->skip_lf = 1;
            break;
        }
        if (character == (unsigned char)'\n') {
            break;
        }
        if (vm->input_length > (unsigned long)(~0UL) - 2UL ||
            !vm_reserve_input_buffer(vm, vm->input_length + 2UL)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        vm->input_buffer[vm->input_length++] = (char)character;
    }
    if (!vm_reserve_input_buffer(vm, vm->input_length + 1UL)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm->input_buffer[vm->input_length] = '\0';
    vm->input_line_active = 1;
    return 1;
}

static int vm_file_eof(B32_VM *vm, unsigned long instruction_pc)
{
    long channel_number;
    int at_eof;
    B32_VM_FILE_CHANNEL *entry;

    if (!pop_integer(vm, &channel_number, instruction_pc)) {
        return 0;
    }
    if (channel_number < 1L ||
        (unsigned long)channel_number > B32_VM_MAX_FILE_CHANNELS) {
        vm_fail(vm, VM_ERROR_FILE_CHANNEL, instruction_pc);
        return 0;
    }
    entry = vm_file_channel(vm, (unsigned long)channel_number,
                            instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (!vm_file_mode_can_read(entry->mode)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    if (entry->skip_lf) {
        unsigned long saved_position;
        unsigned char character;
        long read_count;

        if (!b32_fs_tell(&vm->filesystem, entry->handle,
                         &saved_position)) {
            vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
            return 0;
        }
        read_count = b32_fs_read(&vm->filesystem, entry->handle,
                                 &character, 1UL);
        if (read_count < 0L) {
            vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
            return 0;
        }
        entry->skip_lf = 0;
        if (read_count == 1L && character != (unsigned char)'\n') {
            if (!b32_fs_seek(&vm->filesystem, entry->handle,
                             saved_position)) {
                vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
                return 0;
            }
        }
    }
    if (!b32_fs_eof(&vm->filesystem, entry->handle, &at_eof)) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    return push_integer(vm, at_eof ? -1L : 0L, instruction_pc);
}

static int vm_file_position(B32_VM *vm, unsigned long channel,
                            long position, unsigned long instruction_pc)
{
    B32_VM_FILE_CHANNEL *entry;

    if (position < 1L) {
        vm_fail(vm, VM_ERROR_INVALID_FILE_POSITION, instruction_pc);
        return 0;
    }
    entry = vm_file_channel(vm, channel, instruction_pc);
    if (entry == (B32_VM_FILE_CHANNEL *)0) {
        return 0;
    }
    if (entry->mode != B32_FS_MODE_BINARY ||
        !b32_fs_seek(&vm->filesystem, entry->handle,
                     (unsigned long)(position - 1L))) {
        vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
        return 0;
    }
    return 1;
}

static int vm_get_binary_value(B32_VM *vm,
                               const B32_INSTRUCTION *instruction,
                               unsigned long instruction_pc)
{
    long position;
    unsigned char bytes[4];
    unsigned long bits;
    unsigned long length;
    unsigned long i;
    long integer;
    int ok;
    B32_VALUE value;
    unsigned char *string_data;

    if (!pop_integer(vm, &position, instruction_pc) ||
        !vm_file_position(vm, instruction->operand, position, instruction_pc)) {
        return 0;
    }
    b32_value_init(&value);
    if (instruction->auxiliary == B32_TYPE_INTEGER) {
        if (!vm_file_read_exact(vm, instruction->operand, bytes, 4UL,
                                instruction_pc)) {
            return 0;
        }
        bits = (unsigned long)bytes[0] |
               ((unsigned long)bytes[1] << 8) |
               ((unsigned long)bytes[2] << 16) |
               ((unsigned long)bytes[3] << 24);
        if (bits >= 2147483648UL) {
            integer = -1L - (long)(4294967295UL - bits);
        } else {
            integer = (long)bits;
        }
        b32_value_set_integer(&value, integer);
    } else if (instruction->auxiliary == B32_TYPE_STRING) {
        if (!vm_file_read_exact(vm, instruction->operand, bytes, 4UL,
                                instruction_pc)) {
            return 0;
        }
        length = (unsigned long)bytes[0] |
                 ((unsigned long)bytes[1] << 8) |
                 ((unsigned long)bytes[2] << 16) |
                 ((unsigned long)bytes[3] << 24);
        if (length > 16777216UL ||
            length > (unsigned long)(~0UL) - 1UL) {
            vm_fail(vm, VM_ERROR_FILE_FORMAT, instruction_pc);
            return 0;
        }
        string_data = (unsigned char *)b32_memory_alloc(length + 1UL);
        if (string_data == (unsigned char *)0) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        i = 0UL;
        while (i < length) {
            unsigned long chunk;
            chunk = length - i;
            if (chunk > 4096UL) {
                chunk = 4096UL;
            }
            if (!vm_file_read_exact(vm, instruction->operand,
                                    string_data + i, chunk, instruction_pc)) {
                b32_memory_free(string_data);
                return 0;
            }
            i += chunk;
        }
        string_data[length] = '\0';
        if (!b32_value_set_string(&value, (const char *)string_data, length)) {
            b32_memory_free(string_data);
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        b32_memory_free(string_data);
    } else {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    ok = push_value(vm, &value, instruction_pc);
    b32_value_destroy(&value);
    return ok;
}

static int vm_put_binary_value(B32_VM *vm,
                                const B32_INSTRUCTION *instruction,
                                unsigned long instruction_pc)
{
    B32_VALUE value;
    long position;
    unsigned char bytes[4];
    unsigned long bits;

    b32_value_init(&value);
    if (!pop_value(vm, &value, instruction_pc)) {
        return 0;
    }
    if (!pop_integer(vm, &position, instruction_pc) ||
        !vm_file_position(vm, instruction->operand, position, instruction_pc)) {
        b32_value_destroy(&value);
        return 0;
    }
    if (value.type == B32_TYPE_INTEGER) {
        if (value.integer < 0L) {
            bits = (~((unsigned long)(-(value.integer + 1L)) + 1UL) +
                    1UL) & 4294967295UL;
        } else {
            bits = (unsigned long)value.integer;
        }
        bytes[0] = (unsigned char)(bits & 255UL);
        bytes[1] = (unsigned char)((bits >> 8) & 255UL);
        bytes[2] = (unsigned char)((bits >> 16) & 255UL);
        bytes[3] = (unsigned char)((bits >> 24) & 255UL);
        if (!vm_file_write(vm, instruction->operand, bytes, 4UL,
                           instruction_pc)) {
            b32_value_destroy(&value);
            return 0;
        }
    } else if (value.type == B32_TYPE_STRING) {
        if (value.string_length > 16777216UL ||
            value.string_length > 4294967295UL) {
            b32_value_destroy(&value);
            vm_fail(vm, VM_ERROR_FILE_FORMAT, instruction_pc);
            return 0;
        }
        bits = value.string_length;
        bytes[0] = (unsigned char)(bits & 255UL);
        bytes[1] = (unsigned char)((bits >> 8) & 255UL);
        bytes[2] = (unsigned char)((bits >> 16) & 255UL);
        bytes[3] = (unsigned char)((bits >> 24) & 255UL);
        if (!vm_file_write(vm, instruction->operand, bytes, 4UL,
                           instruction_pc) ||
            !vm_file_write(vm, instruction->operand,
                           (const unsigned char *)value.string,
                           value.string_length, instruction_pc)) {
            b32_value_destroy(&value);
            return 0;
        }
    } else {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    b32_value_destroy(&value);
    return 1;
}

static unsigned long vm_format_integer(long integer, char *buffer)
{
    char reversed[16];
    unsigned long magnitude;
    unsigned long count;
    unsigned long output;
    int negative;

    negative = (integer < 0L);
    if (negative) {
        magnitude = (unsigned long)(-(integer + 1L)) + 1UL;
    } else {
        magnitude = (unsigned long)integer;
    }
    count = 0UL;
    do {
        reversed[count++] = (char)('0' + (magnitude % 10UL));
        magnitude /= 10UL;
    } while (magnitude != 0UL && count < 15UL);
    if (negative) {
        reversed[count++] = '-';
    }
    output = 0UL;
    while (count > 0UL) {
        buffer[output++] = reversed[--count];
    }
    return output;
}

static int vm_write_integer(B32_VM *vm, long integer,
                            unsigned long instruction_pc)
{
    char buffer[16];
    unsigned long length;

    length = vm_format_integer(integer, buffer);
    if (!b32_console_write(&vm->console, buffer, length)) {
        vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
        return 0;
    }
    return 1;
}

static unsigned long vm_format_double(double real, char *buffer)
{
    unsigned long length;

    sprintf(buffer, "%.15g", real);
    length = (unsigned long)strlen(buffer);
    if (strchr(buffer, '.') == (char *)0 &&
        strchr(buffer, 'e') == (char *)0 &&
        strchr(buffer, 'E') == (char *)0 && length + 2UL < 64UL) {
        buffer[length++] = '.';
        buffer[length++] = '0';
        buffer[length] = '\0';
    }
    return length;
}

static int vm_print_value(B32_VM *vm, const B32_INSTRUCTION *instruction,
                          unsigned long instruction_pc)
{
    B32_VALUE value;
    unsigned long separator;
    int to_file;
    int ok;
    char integer_buffer[16];
    char double_buffer[64];
    unsigned long integer_length;
    unsigned long double_length;

    to_file = ((instruction->auxiliary & B32_PRINT_TO_FILE) != 0UL);
    b32_value_init(&value);
    if (!pop_value(vm, &value, instruction_pc)) {
        return 0;
    }
    if (value.type == B32_TYPE_INTEGER) {
        if (to_file) {
            integer_length = vm_format_integer(value.integer, integer_buffer);
            ok = vm_file_write(vm, instruction->operand,
                               (const unsigned char *)integer_buffer,
                               integer_length, instruction_pc);
        } else {
            ok = vm_write_integer(vm, value.integer, instruction_pc);
        }
    } else if (value.type == B32_TYPE_DOUBLE) {
        double_length = vm_format_double(value.real, double_buffer);
        if (to_file) {
            ok = vm_file_write(vm, instruction->operand,
                               (const unsigned char *)double_buffer,
                               double_length, instruction_pc);
        } else {
            ok = b32_console_write(&vm->console, double_buffer,
                                   double_length);
            if (!ok) {
                vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            }
        }
    } else if (value.type == B32_TYPE_STRING) {
        if (to_file) {
            ok = vm_file_write(vm, instruction->operand,
                               (const unsigned char *)value.string,
                               value.string_length, instruction_pc);
        } else {
            ok = b32_console_write(&vm->console, value.string,
                                   value.string_length);
            if (!ok) {
                vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            }
        }
    } else {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        ok = 0;
    }
    b32_value_destroy(&value);
    if (!ok) {
        return 0;
    }
    separator = instruction->auxiliary & B32_INPUT_TYPE_MASK;
    if (separator == B32_SEPARATOR_COMMA) {
        if (to_file) {
            ok = vm_file_write(vm, instruction->operand,
                               (const unsigned char *)"\t", 1UL,
                               instruction_pc);
        } else {
            ok = b32_console_tab(&vm->console);
            if (!ok) {
                vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            }
        }
    } else if (separator == B32_SEPARATOR_NONE) {
        if (to_file) {
            ok = vm_file_write(vm, instruction->operand,
                               (const unsigned char *)"\n", 1UL,
                               instruction_pc);
        } else {
            ok = b32_console_newline(&vm->console);
            if (!ok) {
                vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            }
        }
    } else {
        ok = 1;
    }
    return ok;
}

static void vm_clear_input_line(B32_VM *vm)
{
    if (vm == (B32_VM *)0) {
        return;
    }
    b32_memory_free(vm->input_buffer);
    vm->input_buffer = (char *)0;
    vm->input_length = 0UL;
    vm->input_offset = 0UL;
    vm->input_capacity = 0UL;
    vm->input_line_active = 0;
}

static int vm_reserve_input_buffer(B32_VM *vm, unsigned long needed)
{
    char *buffer;
    unsigned long capacity;

    if (needed <= vm->input_capacity) {
        return 1;
    }
    capacity = (vm->input_capacity == 0UL) ? 64UL : vm->input_capacity;
    while (capacity < needed) {
        if (capacity > (unsigned long)(~0UL) / 2UL) {
            capacity = needed;
            break;
        }
        capacity *= 2UL;
    }
    buffer = (char *)b32_memory_alloc(capacity);
    if (buffer == (char *)0) {
        return 0;
    }
    if (vm->input_length > 0UL) {
        memcpy(buffer, vm->input_buffer, (size_t)vm->input_length);
    }
    b32_memory_free(vm->input_buffer);
    vm->input_buffer = buffer;
    vm->input_capacity = capacity;
    return 1;
}

/* Reads one physical console line and normalizes CR, LF and CRLF. */
static int vm_read_console_line(B32_VM *vm, unsigned long instruction_pc)
{
    int character;

    if (vm->console.read_char == (B32_CONSOLE_READ_CHAR_FN)0) {
        vm_fail(vm, VM_ERROR_INPUT_UNAVAILABLE, instruction_pc);
        return 0;
    }
    vm->input_length = 0UL;
    vm->input_offset = 0UL;
    for (;;) {
        if (vm->console_skip_lf) {
            vm->console_skip_lf = 0;
            character = b32_console_read_char(&vm->console);
            if (character == '\n') {
                continue;
            }
        } else {
            character = b32_console_read_char(&vm->console);
        }
        if (character == -1) {
            if (vm->input_length == 0UL) {
                vm_fail(vm, VM_ERROR_INPUT_EOF, instruction_pc);
                return 0;
            }
            break;
        }
        if (character < 0) {
            vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            return 0;
        }
        if (character == '\r') {
            vm->console_skip_lf = 1;
            break;
        }
        if (character == '\n') {
            break;
        }
        if (vm->input_length > (unsigned long)(~0UL) - 2UL ||
            !vm_reserve_input_buffer(vm, vm->input_length + 2UL)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        vm->input_buffer[vm->input_length++] = (char)character;
    }
    if (!vm_reserve_input_buffer(vm, vm->input_length + 1UL)) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    vm->input_buffer[vm->input_length] = '\0';
    vm->input_line_active = 1;
    return 1;
}

static int vm_is_input_space(char character)
{
    return character == ' ' || character == '\t';
}

static int vm_extract_input_field(B32_VM *vm, B32_VALUE_TYPE type,
                                  B32_VALUE *value,
                                  unsigned long instruction_pc)
{
    unsigned long position;
    unsigned long start;
    unsigned long end;
    unsigned long decoded_length;
    char *decoded;
    char *numeric_text;
    double real_value;
    int quoted;
    int closed;
    int ok;

    position = vm->input_offset;
    while (position < vm->input_length &&
           vm_is_input_space(vm->input_buffer[position])) {
        position++;
    }
    start = position;
    quoted = (type == B32_TYPE_STRING && position < vm->input_length &&
              vm->input_buffer[position] == '"');
    if (quoted) {
        position++;
        decoded = (char *)b32_memory_alloc(vm->input_length - position + 1UL);
        if (decoded == (char *)0) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
        decoded_length = 0UL;
        closed = 0;
        while (position < vm->input_length) {
            if (vm->input_buffer[position] == '"') {
                if (position + 1UL < vm->input_length &&
                    vm->input_buffer[position + 1UL] == '"') {
                    decoded[decoded_length++] = '"';
                    position += 2UL;
                } else {
                    position++;
                    closed = 1;
                    break;
                }
            } else {
                decoded[decoded_length++] = vm->input_buffer[position++];
            }
        }
        if (!closed) {
            b32_memory_free(decoded);
            vm_fail(vm, VM_ERROR_INPUT_FORMAT, instruction_pc);
            return 0;
        }
        while (position < vm->input_length &&
               vm_is_input_space(vm->input_buffer[position])) {
            position++;
        }
        if (position < vm->input_length && vm->input_buffer[position] != ',') {
            b32_memory_free(decoded);
            vm_fail(vm, VM_ERROR_INPUT_FORMAT, instruction_pc);
            return 0;
        }
        ok = b32_value_set_string(value, decoded, decoded_length);
        b32_memory_free(decoded);
        if (!ok) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            return 0;
        }
    } else {
        while (position < vm->input_length &&
               vm->input_buffer[position] != ',') {
            position++;
        }
        end = position;
        while (end > start && vm_is_input_space(vm->input_buffer[end - 1UL])) {
            end--;
        }
        if (type == B32_TYPE_STRING) {
            ok = b32_value_set_string(value, vm->input_buffer + start,
                                      end - start);
            if (!ok) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                return 0;
            }
        } else if (type == B32_TYPE_DOUBLE) {
            numeric_text = (char *)b32_memory_alloc(end - start + 1UL);
            if (numeric_text == (char *)0) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                return 0;
            }
            if (end > start) {
                memcpy(numeric_text, vm->input_buffer + start,
                       (size_t)(end - start));
            }
            numeric_text[end - start] = '\0';
            if (!vm_parse_double(numeric_text, end - start, &real_value)) {
                b32_memory_free(numeric_text);
                vm_fail(vm, VM_ERROR_INPUT_FORMAT, instruction_pc);
                return 0;
            }
            b32_memory_free(numeric_text);
            b32_value_set_double(value, real_value);
        } else {
            unsigned long cursor;
            unsigned long magnitude;
            unsigned long limit;
            int negative;
            int digit;
            long integer;

            cursor = start;
            while (cursor < end && vm_is_input_space(vm->input_buffer[cursor])) {
                cursor++;
            }
            negative = 0;
            if (cursor < end && (vm->input_buffer[cursor] == '+' ||
                                 vm->input_buffer[cursor] == '-')) {
                negative = (vm->input_buffer[cursor] == '-') ? 1 : 0;
                cursor++;
            }
            if (cursor >= end) {
                vm_fail(vm, VM_ERROR_INPUT_FORMAT, instruction_pc);
                return 0;
            }
            magnitude = 0UL;
            limit = negative ? 2147483648UL : 2147483647UL;
            while (cursor < end) {
                digit = (int)vm->input_buffer[cursor] - (int)'0';
                if (digit < 0 || digit > 9 ||
                    magnitude > (limit - (unsigned long)digit) / 10UL) {
                    vm_fail(vm, VM_ERROR_INPUT_FORMAT, instruction_pc);
                    return 0;
                }
                magnitude = magnitude * 10UL + (unsigned long)digit;
                cursor++;
            }
            if (negative) {
                integer = (magnitude == 2147483648UL) ?
                          (-2147483647L - 1L) : -(long)magnitude;
            } else {
                integer = (long)magnitude;
            }
            b32_value_set_integer(value, integer);
        }
    }

    if (position < vm->input_length && vm->input_buffer[position] == ',') {
        vm->input_offset = position + 1UL;
        vm->input_line_active = 1;
    } else {
        vm->input_offset = vm->input_length;
        vm->input_line_active = 0;
    }
    return 1;
}

static int vm_write_input_prompt(B32_VM *vm,
                                 const B32_INSTRUCTION *instruction,
                                 unsigned long instruction_pc)
{
    unsigned long i;
    unsigned long end;
    unsigned long output_length;
    char *decoded;
    int ok;

    if (instruction->text == (char *)0 || instruction->text_length == 0UL) {
        return 1;
    }
    if (instruction->text_length < 2UL || instruction->text[0] != '"' ||
        instruction->text[instruction->text_length - 1UL] != '"') {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    end = instruction->text_length - 1UL;
    decoded = (char *)b32_memory_alloc(end);
    if (decoded == (char *)0) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    output_length = 0UL;
    i = 1UL;
    while (i < end) {
        if (instruction->text[i] == '"' && i + 1UL < end &&
            instruction->text[i + 1UL] == '"') {
            decoded[output_length++] = '"';
            i += 2UL;
        } else {
            decoded[output_length++] = instruction->text[i++];
        }
    }
    ok = b32_console_write(&vm->console, decoded, output_length);
    b32_memory_free(decoded);
    if (!ok) {
        vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
        return 0;
    }
    return 1;
}

static int vm_input_value(B32_VM *vm, const B32_INSTRUCTION *instruction,
                          unsigned long instruction_pc)
{
    unsigned long flags;
    unsigned long type;
    B32_VALUE value;
    int line_mode;
    int from_file;
    B32_VM_FILE_CHANNEL *entry;

    flags = instruction->auxiliary;
    type = flags & B32_INPUT_TYPE_MASK;
    line_mode = ((flags & B32_INPUT_LINE_MODE) != 0UL);
    from_file = ((flags & B32_INPUT_FROM_FILE) != 0UL);
    if (type != B32_TYPE_INTEGER && type != B32_TYPE_DOUBLE &&
        type != B32_TYPE_STRING) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    if (from_file) {
        entry = vm_file_channel(vm, instruction->operand, instruction_pc);
        if (entry == (B32_VM_FILE_CHANNEL *)0) {
            return 0;
        }
        if (!vm_file_mode_can_read(entry->mode)) {
            vm_fail(vm, VM_ERROR_FILESYSTEM, instruction_pc);
            return 0;
        }
    }
    if ((flags & B32_INPUT_BEGIN) != 0UL) {
        vm_clear_input_line(vm);
    }
    if (!from_file && (flags & B32_INPUT_HAS_PROMPT) != 0UL) {
        if (!vm_write_input_prompt(vm, instruction, instruction_pc)) {
            return 0;
        }
    } else if (!from_file && (flags & B32_INPUT_BEGIN) != 0UL &&
               !line_mode) {
        if (!b32_console_write(&vm->console, "? ", 2UL)) {
            vm_fail(vm, VM_ERROR_CONSOLE, instruction_pc);
            return 0;
        }
    }
    if (line_mode || !vm->input_line_active) {
        if (from_file) {
            if (!vm_read_file_line(vm, instruction->operand, instruction_pc)) {
                vm_clear_input_line(vm);
                return 0;
            }
        } else if (!vm_read_console_line(vm, instruction_pc)) {
            vm_clear_input_line(vm);
            return 0;
        }
    }
    b32_value_init(&value);
    if (line_mode) {
        if (!b32_value_set_string(&value, vm->input_buffer,
                                  vm->input_length)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        }
        vm->input_line_active = 0;
    } else if (!vm_extract_input_field(vm, (B32_VALUE_TYPE)type, &value,
                                       instruction_pc)) {
        /* vm_extract_input_field records the precise input error. */
    }
    if (vm->error == VM_ERROR_NONE) {
        (void)push_value(vm, &value, instruction_pc);
    }
    b32_value_destroy(&value);
    if ((flags & B32_INPUT_END) != 0UL) {
        vm_clear_input_line(vm);
    }
    return vm->error == VM_ERROR_NONE;
}

static int vm_intrinsic_require_integer(B32_VM *vm,
                                        const B32_VALUE *value,
                                        unsigned long instruction_pc,
                                        long *integer)
{
    if (value->type != B32_TYPE_INTEGER) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    *integer = value->integer;
    return 1;
}

static int vm_intrinsic_require_string(B32_VM *vm,
                                       const B32_VALUE *value,
                                       unsigned long instruction_pc)
{
    if (value->type != B32_TYPE_STRING) {
        vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
        return 0;
    }
    return 1;
}

static void vm_intrinsic_string_status(B32_VM *vm,
                                       B32_STRING_STATUS status,
                                       unsigned long instruction_pc)
{
    if (status == B32_STRING_OUT_OF_MEMORY) {
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
    } else if (status == B32_STRING_OVERFLOW) {
        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
    } else if (status == B32_STRING_INVALID_NUMBER) {
        vm_fail(vm, VM_ERROR_NUMERIC_CONVERSION, instruction_pc);
    } else if (status != B32_STRING_OK) {
        vm_fail(vm, VM_ERROR_INVALID_INTRINSIC_ARGUMENT, instruction_pc);
    }
}

static void vm_intrinsic_math_status(B32_VM *vm,
                                     B32_MATH_STATUS status,
                                     unsigned long instruction_pc)
{
    if (status == B32_MATH_OVERFLOW) {
        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, instruction_pc);
    } else if (status != B32_MATH_OK) {
        vm_fail(vm, VM_ERROR_INVALID_INTRINSIC_ARGUMENT, instruction_pc);
    }
}

static int vm_execute_intrinsic(B32_VM *vm,
                                const B32_INSTRUCTION *instruction,
                                unsigned long instruction_pc)
{
    B32_VALUE arguments[3];
    B32_VALUE result;
    B32_STRING_STATUS string_status;
    B32_MATH_STATUS math_status;
    char *result_text;
    unsigned long result_length;
    unsigned long i;
    unsigned long count;
    long a;
    long b;
    long c;
    long number;
    int character;
    int ok;
    int clock_text_result;
    char clock_text[32];
    unsigned long clock_text_length;
    unsigned char key;
    int key_status;
    int trim_left;
    int trim_right;

    count = instruction->auxiliary;
    if (count > 3UL) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
        return 0;
    }
    for (i = 0UL; i < 3UL; i++) {
        b32_value_init(&arguments[i]);
    }
    b32_value_init(&result);
    result_text = (char *)0;
    result_length = 0UL;
    clock_text_result = 0;
    clock_text[0] = '\0';
    clock_text_length = 0UL;
    ok = 0;

    i = count;
    while (i > 0UL) {
        i--;
        if (!b32_stack_pop(&vm->stack, &arguments[i])) {
            vm_fail(vm, VM_ERROR_STACK_UNDERFLOW, instruction_pc);
            goto cleanup;
        }
    }

    string_status = B32_STRING_OK;
    math_status = B32_MATH_OK;
    number = 0L;
    a = 0L;
    b = 0L;
    c = 0L;
    character = 0;

    switch ((B32_INTRINSIC)instruction->operand) {
        case B32_INTR_LEN:
            if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc)) goto cleanup;
            string_status = b32_string_len(arguments[0].string,
                arguments[0].string_length, &number);
            break;
        case B32_INTR_LEFT:
        case B32_INTR_RIGHT:
            if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc) ||
                !vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &a)) goto cleanup;
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_LEFT) {
                string_status = b32_string_left(arguments[0].string,
                    arguments[0].string_length, a, &result_text, &result_length);
            } else {
                string_status = b32_string_right(arguments[0].string,
                    arguments[0].string_length, a, &result_text, &result_length);
            }
            break;
        case B32_INTR_MID:
            if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc) ||
                !vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &a)) goto cleanup;
            b = 0L;
            if (count == 3UL &&
                !vm_intrinsic_require_integer(vm, &arguments[2], instruction_pc, &b)) goto cleanup;
            string_status = b32_string_mid(arguments[0].string,
                arguments[0].string_length, a, (count == 3UL), b,
                &result_text, &result_length);
            break;
        case B32_INTR_INSTR:
            if (count == 2UL) {
                a = 1L;
                if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc) ||
                    !vm_intrinsic_require_string(vm, &arguments[1], instruction_pc)) goto cleanup;
                string_status = b32_string_instr(a,
                    arguments[0].string, arguments[0].string_length,
                    arguments[1].string, arguments[1].string_length, &number);
            } else {
                if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a) ||
                    !vm_intrinsic_require_string(vm, &arguments[1], instruction_pc) ||
                    !vm_intrinsic_require_string(vm, &arguments[2], instruction_pc)) goto cleanup;
                string_status = b32_string_instr(a,
                    arguments[1].string, arguments[1].string_length,
                    arguments[2].string, arguments[2].string_length, &number);
            }
            break;
        case B32_INTR_CHR:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            string_status = b32_string_chr(a, &result_text, &result_length);
            break;
        case B32_INTR_ASC:
            if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc)) goto cleanup;
            string_status = b32_string_asc(arguments[0].string,
                arguments[0].string_length, &number);
            break;
        case B32_INTR_STR:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            string_status = b32_string_str(a, &result_text, &result_length);
            break;
        case B32_INTR_VAL:
            if (!vm_intrinsic_require_string(vm, &arguments[0], instruction_pc)) goto cleanup;
            string_status = b32_string_val(arguments[0].string,
                arguments[0].string_length, &number);
            break;
        case B32_INTR_SPACE:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            string_status = b32_string_space(a, &result_text, &result_length);
            break;
        case B32_INTR_STRING:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            if (arguments[1].type == B32_TYPE_INTEGER) {
                if (!vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &b)) goto cleanup;
                if (b < 0L || b > 255L) {
                    vm_fail(vm, VM_ERROR_INVALID_INTRINSIC_ARGUMENT, instruction_pc);
                    goto cleanup;
                }
                character = (int)b;
            } else if (arguments[1].type == B32_TYPE_STRING) {
                if (arguments[1].string_length != 1UL) {
                    vm_fail(vm, VM_ERROR_INVALID_INTRINSIC_ARGUMENT, instruction_pc);
                    goto cleanup;
                }
                character = (unsigned char)arguments[1].string[0];
            } else {
                vm_fail(vm, VM_ERROR_INVALID_TYPE, instruction_pc);
                goto cleanup;
            }
            string_status = b32_string_repeat(a, character,
                &result_text, &result_length);
            break;
        case B32_INTR_ABS:
        case B32_INTR_SGN:
        case B32_INTR_SQR:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_ABS) {
                math_status = b32_math_abs(a, &number);
            } else if ((B32_INTRINSIC)instruction->operand == B32_INTR_SGN) {
                math_status = b32_math_sgn(a, &number);
            } else {
                math_status = b32_math_sqr(a, &number);
            }
            break;
        case B32_INTR_MIN:
        case B32_INTR_MAX:
            if (!vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a) ||
                !vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &b)) goto cleanup;
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_MIN) {
                math_status = b32_math_min(a, b, &number);
            } else {
                math_status = b32_math_max(a, b, &number);
            }
            break;
        case B32_INTR_RND:
            if (count == 1UL &&
                !vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            math_status = b32_math_rnd(&vm->random_state,
                count == 1UL, a, &number);
            break;
        case B32_INTR_GCD:
        case B32_INTR_LCM:
            if (count != 2UL ||
                !vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a) ||
                !vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &b)) goto cleanup;
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_GCD) {
                math_status = b32_math_gcd(a, b, &number);
            } else {
                math_status = b32_math_lcm(a, b, &number);
            }
            break;
        case B32_INTR_CLAMP:
            if (count != 3UL ||
                !vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a) ||
                !vm_intrinsic_require_integer(vm, &arguments[1], instruction_pc, &b) ||
                !vm_intrinsic_require_integer(vm, &arguments[2], instruction_pc, &c)) goto cleanup;
            math_status = b32_math_clamp(a, b, c, &number);
            break;
        case B32_INTR_ISODD:
        case B32_INTR_ISEVEN:
            if (count != 1UL ||
                !vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_ISODD) {
                math_status = b32_math_is_odd(a, &number);
            } else {
                math_status = b32_math_is_even(a, &number);
            }
            break;
        case B32_INTR_HEX:
        case B32_INTR_OCT:
        case B32_INTR_BIN:
            if (count != 1UL ||
                !vm_intrinsic_require_integer(vm, &arguments[0], instruction_pc, &a)) goto cleanup;
            character = ((B32_INTRINSIC)instruction->operand == B32_INTR_HEX) ? 16 :
                        (((B32_INTRINSIC)instruction->operand == B32_INTR_OCT) ? 8 : 2);
            string_status = b32_string_format_base(a, (unsigned int)character,
                                                    &result_text, &result_length);
            break;
        case B32_INTR_HEXVAL:
        case B32_INTR_OCTVAL:
        case B32_INTR_BINVAL:
            if (count != 1UL ||
                !vm_intrinsic_require_string(vm, &arguments[0], instruction_pc)) goto cleanup;
            character = ((B32_INTRINSIC)instruction->operand == B32_INTR_HEXVAL) ? 16 :
                        (((B32_INTRINSIC)instruction->operand == B32_INTR_OCTVAL) ? 8 : 2);
            string_status = b32_string_parse_base(arguments[0].string,
                arguments[0].string_length, (unsigned int)character, &number);
            break;
        case B32_INTR_DATE:
            if (count != 0UL ||
                !b32_clock_get_date(&vm->clock_service, clock_text,
                                    (unsigned long)sizeof(clock_text),
                                    &clock_text_length)) {
                vm_fail(vm, VM_ERROR_CLOCK, instruction_pc);
                goto cleanup;
            }
            clock_text_result = 1;
            break;
        case B32_INTR_TIME:
            if (count != 0UL ||
                !b32_clock_get_time(&vm->clock_service, clock_text,
                                    (unsigned long)sizeof(clock_text),
                                    &clock_text_length)) {
                vm_fail(vm, VM_ERROR_CLOCK, instruction_pc);
                goto cleanup;
            }
            clock_text_result = 1;
            break;
        case B32_INTR_TIMER:
            if (count != 0UL ||
                !b32_clock_get_timer(&vm->clock_service, &number) ||
                number < 0L || number > 86399L) {
                vm_fail(vm, VM_ERROR_CLOCK, instruction_pc);
                goto cleanup;
            }
            break;
        case B32_INTR_INKEY:
            if (count != 0UL) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
                goto cleanup;
            }
            key_status = b32_keyboard_poll(&vm->keyboard, &key);
            if (key_status < 0) {
                vm_fail(vm, VM_ERROR_KEYBOARD, instruction_pc);
                goto cleanup;
            }
            result_text = (char *)b32_memory_alloc(key_status ? 2UL : 1UL);
            if (result_text == (char *)0) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                goto cleanup;
            }
            result_length = key_status ? 1UL : 0UL;
            if (key_status) {
                result_text[0] = (char)key;
            }
            result_text[result_length] = '\0';
            break;
        case B32_INTR_UCASE:
        case B32_INTR_LCASE:
        case B32_INTR_LTRIM:
        case B32_INTR_RTRIM:
        case B32_INTR_TRIM:
        case B32_INTR_REVERSE:
            if (count != 1UL ||
                !vm_intrinsic_require_string(vm, &arguments[0], instruction_pc)) {
                goto cleanup;
            }
            if ((B32_INTRINSIC)instruction->operand == B32_INTR_UCASE ||
                (B32_INTRINSIC)instruction->operand == B32_INTR_LCASE) {
                string_status = b32_string_case(arguments[0].string,
                    arguments[0].string_length,
                    (B32_INTRINSIC)instruction->operand == B32_INTR_UCASE,
                    &result_text, &result_length);
            } else if ((B32_INTRINSIC)instruction->operand == B32_INTR_REVERSE) {
                string_status = b32_string_reverse(arguments[0].string,
                    arguments[0].string_length, &result_text, &result_length);
            } else {
                trim_left = ((B32_INTRINSIC)instruction->operand == B32_INTR_LTRIM ||
                             (B32_INTRINSIC)instruction->operand == B32_INTR_TRIM);
                trim_right = ((B32_INTRINSIC)instruction->operand == B32_INTR_RTRIM ||
                              (B32_INTRINSIC)instruction->operand == B32_INTR_TRIM);
                string_status = b32_string_trim(arguments[0].string,
                    arguments[0].string_length, trim_left, trim_right,
                    &result_text, &result_length);
            }
            break;
        default:
            vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
            goto cleanup;
    }

    if (vm->error != VM_ERROR_NONE) {
        goto cleanup;
    }
    if (string_status != B32_STRING_OK) {
        vm_intrinsic_string_status(vm, string_status, instruction_pc);
        goto cleanup;
    }
    if (math_status != B32_MATH_OK) {
        vm_intrinsic_math_status(vm, math_status, instruction_pc);
        goto cleanup;
    }

    if (clock_text_result) {
        if (!b32_value_set_string(&result, clock_text, clock_text_length)) {
            vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
            goto cleanup;
        }
    } else {
        switch ((B32_INTRINSIC)instruction->operand) {
            case B32_INTR_LEFT:
            case B32_INTR_RIGHT:
            case B32_INTR_MID:
            case B32_INTR_CHR:
            case B32_INTR_STR:
            case B32_INTR_SPACE:
            case B32_INTR_STRING:
            case B32_INTR_INKEY:
            case B32_INTR_UCASE:
            case B32_INTR_LCASE:
            case B32_INTR_LTRIM:
            case B32_INTR_RTRIM:
            case B32_INTR_TRIM:
            case B32_INTR_REVERSE:
            case B32_INTR_HEX:
            case B32_INTR_OCT:
            case B32_INTR_BIN:
                if (!b32_value_set_string(&result, result_text, result_length)) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
                    goto cleanup;
                }
                break;
            default:
                if (!b32_value_set_integer(&result, number)) {
                    vm_fail(vm, VM_ERROR_INVALID_BYTECODE, instruction_pc);
                    goto cleanup;
                }
                break;
        }
    }
    ok = push_value(vm, &result, instruction_pc);

cleanup:
    b32_memory_free(result_text);
    for (i = 0UL; i < 3UL; i++) {
        b32_value_destroy(&arguments[i]);
    }
    b32_value_destroy(&result);
    return ok;
}

static int vm_read_data_item(B32_VM *vm,
                             const B32_INSTRUCTION *instruction,
                             unsigned long instruction_pc)
{
    const B32_DATA_ITEM *item;
    B32_VALUE value;
    int ok;

    if (vm->bytecode == (const B32_BYTECODE *)0 ||
        vm->data_index >= vm->bytecode->data_count) {
        vm_fail(vm, VM_ERROR_OUT_OF_DATA, instruction_pc);
        return 0;
    }
    item = &vm->bytecode->data_items[vm->data_index];
    if ((item->type != B32_TYPE_INTEGER && item->type != B32_TYPE_DOUBLE &&
         item->type != B32_TYPE_STRING) ||
        (instruction->operand != (unsigned long)item->type &&
         !(instruction->operand == (unsigned long)B32_TYPE_DOUBLE &&
           item->type == B32_TYPE_INTEGER))) {
        vm_fail(vm, VM_ERROR_DATA_TYPE, instruction_pc);
        return 0;
    }
    b32_value_init(&value);
    if (item->type == B32_TYPE_INTEGER &&
        instruction->operand == (unsigned long)B32_TYPE_DOUBLE) {
        ok = b32_value_set_double(&value, (double)item->integer);
    } else if (item->type == B32_TYPE_INTEGER) {
        ok = b32_value_set_integer(&value, item->integer);
    } else if (item->type == B32_TYPE_DOUBLE) {
        double real_value;
        ok = vm_parse_double(item->text, item->text_length, &real_value);
        if (ok) {
            b32_value_set_double(&value, real_value);
        }
    } else {
        ok = b32_value_set_string(&value, item->text,
                                  item->text_length);
    }
    if (!ok) {
        b32_value_destroy(&value);
        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, instruction_pc);
        return 0;
    }
    ok = push_value(vm, &value, instruction_pc);
    b32_value_destroy(&value);
    if (ok) {
        vm->data_index++;
    }
    return ok;
}

static int vm_execute_one(B32_VM *vm)
{
    const B32_INSTRUCTION *instruction;
    unsigned long current_pc;
    unsigned long index;
    B32_VALUE value;
    B32_VALUE other;
    long integer;
    unsigned long temporary_count;
    B32_VALUE *active_temporaries;
    long array_bound;
    int condition;

    /*
     * Several opcodes construct temporary values with b32_value_set_*().
     * Those setters release any previous payload, so both temporaries must
     * start in a well-defined empty state on every dispatch.
     */
    b32_value_init(&value);
    b32_value_init(&other);

    current_pc = vm->pc;
    if (current_pc >= vm->bytecode->instruction_count) {
        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
        return 0;
    }
    instruction = &vm->bytecode->instructions[current_pc];
    vm->pc++;

    switch (instruction->opcode) {
        case BC_NOP:
            break;
        case BC_STATEMENT_BEGIN:
            (void)vm_capture_statement(vm, instruction, current_pc);
            break;
        case BC_STATEMENT_END:
            break;
        case BC_HALT:
            vm->status = VM_STATUS_HALTED;
            break;
        case BC_STOP:
            vm->status = VM_STATUS_STOPPED;
            break;
        case BC_PUSH_I32:
            (void)push_integer(vm, instruction->integer, current_pc);
            break;
        case BC_PUSH_F64:
            {
                double real_value;
                if (instruction->text == (char *)0 ||
                    !vm_parse_double(instruction->text,
                                     instruction->text_length,
                                     &real_value)) {
                    vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
                } else {
                    (void)push_double(vm, real_value, current_pc);
                }
            }
            break;
        case BC_PUSH_STRING:
            (void)vm_push_string_literal(vm, instruction, current_pc);
            break;
        case BC_DECLARE_ARRAY:
            if (!pop_integer(vm, &array_bound, current_pc)) {
                break;
            }
            if (array_bound < instruction->integer ||
                instruction->integer < 0L || instruction->integer > 1L) {
                vm_fail(vm, VM_ERROR_INVALID_ARRAY_BOUND, current_pc);
            } else {
                (void)vm_declare_array(vm, instruction->text,
                    instruction->text_length, instruction->operand,
                    (B32_VALUE_TYPE)instruction->auxiliary,
                    (unsigned long)array_bound, instruction->integer,
                    current_pc);
            }
            break;
        case BC_LOAD_ARRAY:
            (void)vm_load_array_element(vm, instruction, current_pc);
            break;
        case BC_STORE_ARRAY:
            (void)vm_store_array_element(vm, instruction, current_pc);
            break;
        case BC_PUSH_ARRAY_REFERENCE:
            (void)vm_push_array_reference(vm, instruction, current_pc);
            break;
        case BC_DECLARE_SCALAR:
            if (instruction->text == (char *)0 ||
                (instruction->auxiliary != B32_TYPE_INTEGER &&
                 instruction->auxiliary != B32_TYPE_DOUBLE &&
                 instruction->auxiliary != B32_TYPE_STRING)) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else if (instruction->operand == B32_STORAGE_GLOBAL) {
                if (!vm_get_or_create_global(vm, instruction->text,
                        instruction->text_length,
                        (B32_VALUE_TYPE)instruction->auxiliary, &index)) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, current_pc);
                } else if (vm->globals[index].value.type !=
                           (B32_VALUE_TYPE)instruction->auxiliary) {
                    vm_fail(vm, VM_ERROR_INVALID_TYPE, current_pc);
                }
            } else if (instruction->operand == B32_STORAGE_LOCAL) {
                if (vm->call_depth == 0UL ||
                    !vm_get_or_create_local(
                        &vm->call_frames[vm->call_depth - 1UL],
                        instruction->text, instruction->text_length,
                        (B32_VALUE_TYPE)instruction->auxiliary, &index)) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, current_pc);
                }
            } else {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            }
            break;
        case BC_LOAD_VARIABLE:
            if (instruction->text == (char *)0) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else if (instruction->operand == B32_STORAGE_GLOBAL) {
                (void)vm_load_global(vm, instruction->text,
                                     instruction->text_length, current_pc);
            } else if (instruction->operand == B32_STORAGE_LOCAL) {
                (void)vm_load_local(vm, instruction->text,
                                    instruction->text_length, current_pc);
            } else {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            }
            break;
        case BC_STORE_VARIABLE:
            if (instruction->text == (char *)0 ||
                (instruction->operand != B32_STORAGE_GLOBAL &&
                 instruction->operand != B32_STORAGE_LOCAL)) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                b32_value_init(&value);
                if (pop_value(vm, &value, current_pc)) {
                    if (instruction->operand == B32_STORAGE_GLOBAL) {
                        (void)vm_store_global(vm, instruction->text,
                                instruction->text_length, &value, current_pc);
                    } else {
                        (void)vm_store_local(vm, instruction->text,
                                instruction->text_length, &value, current_pc);
                    }
                }
                b32_value_destroy(&value);
            }
            break;
        case BC_LOAD_TEMPORARY:
            active_temporaries = vm_active_temporaries(vm, &temporary_count);
            if (instruction->operand >= temporary_count ||
                active_temporaries == (B32_VALUE *)0) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                (void)push_value(vm, &active_temporaries[instruction->operand],
                                 current_pc);
            }
            break;
        case BC_STORE_TEMPORARY:
            active_temporaries = vm_active_temporaries(vm, &temporary_count);
            if (instruction->operand >= temporary_count ||
                active_temporaries == (B32_VALUE *)0) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                b32_value_init(&value);
                if (pop_value(vm, &value, current_pc)) {
                    if (!b32_value_copy(&active_temporaries[instruction->operand],
                                        &value)) {
                        vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, current_pc);
                    }
                }
                b32_value_destroy(&value);
            }
            break;
        case BC_POP:
            if (!b32_stack_pop(&vm->stack, (B32_VALUE *)0)) {
                vm_fail(vm, VM_ERROR_STACK_UNDERFLOW, current_pc);
            }
            break;
        case BC_DUPLICATE:
            {
                const B32_VALUE *top;
                top = b32_stack_peek(&vm->stack, 0UL);
                if (top == (const B32_VALUE *)0) {
                    vm_fail(vm, VM_ERROR_STACK_UNDERFLOW, current_pc);
                } else {
                    (void)push_value(vm, top, current_pc);
                }
            }
            break;
        case BC_SWAP:
            b32_value_init(&value);
            b32_value_init(&other);
            if (pop_value(vm, &value, current_pc) &&
                pop_value(vm, &other, current_pc)) {
                (void)push_value(vm, &value, current_pc);
                (void)push_value(vm, &other, current_pc);
            }
            b32_value_destroy(&value);
            b32_value_destroy(&other);
            break;
        case BC_ADD:
        case BC_SUBTRACT:
        case BC_MULTIPLY:
        case BC_DIVIDE:
        case BC_MODULO:
        case BC_POWER:
            (void)vm_binary_arithmetic(vm, instruction->opcode, current_pc);
            break;
        case BC_LOGICAL_AND:
        case BC_LOGICAL_OR:
        case BC_LOGICAL_XOR:
            (void)vm_binary_logic(vm, instruction->opcode, current_pc);
            break;
        case BC_EQUAL:
        case BC_NOT_EQUAL:
        case BC_LESS:
        case BC_GREATER:
        case BC_LESS_EQUAL:
        case BC_GREATER_EQUAL:
            (void)vm_compare(vm, instruction->opcode, current_pc);
            break;
        case BC_NEGATE:
            if (pop_value(vm, &value, current_pc)) {
                if (value.type == B32_TYPE_INTEGER) {
                    if (value.integer == B32_I32_MIN) {
                        vm_fail(vm, VM_ERROR_INTEGER_OVERFLOW, current_pc);
                    } else {
                        (void)push_integer(vm, -value.integer, current_pc);
                    }
                } else if (value.type == B32_TYPE_DOUBLE) {
                    (void)push_double(vm, -value.real, current_pc);
                } else {
                    vm_fail(vm, VM_ERROR_INVALID_TYPE, current_pc);
                }
            }
            b32_value_destroy(&value);
            break;
        case BC_LOGICAL_NOT:
            if (pop_integer(vm, &integer, current_pc)) {
                (void)push_integer(vm, (integer == 0L) ? -1L : 0L,
                                   current_pc);
            }
            break;
        case BC_JUMP:
            if (instruction->operand >= vm->bytecode->instruction_count) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                vm->pc = instruction->operand;
            }
            break;
        case BC_JUMP_IF_FALSE:
        case BC_JUMP_IF_TRUE:
            if (pop_integer(vm, &integer, current_pc)) {
                condition = (integer != 0L);
                if ((instruction->opcode == BC_JUMP_IF_FALSE && !condition) ||
                    (instruction->opcode == BC_JUMP_IF_TRUE && condition)) {
                    if (instruction->operand >=
                        vm->bytecode->instruction_count) {
                        vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
                    } else {
                        vm->pc = instruction->operand;
                    }
                }
            }
            break;
        case BC_GOSUB:
            if (instruction->operand >= vm->bytecode->instruction_count) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else if (!vm_reserve_gosub(vm, vm->gosub_count + 1UL)) {
                vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, current_pc);
            } else {
                vm->gosub_returns[vm->gosub_count].return_pc = vm->pc;
                vm->gosub_returns[vm->gosub_count].call_depth = vm->call_depth;
                vm->gosub_count++;
                vm->pc = instruction->operand;
            }
            break;
        case BC_RETURN_GOSUB:
            if (vm->gosub_count == 0UL ||
                vm->gosub_returns[vm->gosub_count - 1UL].call_depth !=
                vm->call_depth) {
                vm_fail(vm, VM_ERROR_RETURN_MISMATCH, current_pc);
            } else {
                vm->pc = vm->gosub_returns[--vm->gosub_count].return_pc;
            }
            break;
        case BC_RETURN_CONTEXT:
            (void)vm_return_context(vm, current_pc);
            break;
        case BC_CALL_SUB:
        case BC_CALL_FUNCTION:
            (void)vm_call_procedure(vm, instruction, current_pc);
            break;
        case BC_RETURN_SUB:
            (void)vm_return_from_procedure(vm, 0, current_pc);
            break;
        case BC_RETURN_FUNCTION:
            (void)vm_return_from_procedure(vm, 1, current_pc);
            break;
        case BC_LOAD_ERR:
            (void)push_integer(vm, (long)vm->last_error, current_pc);
            break;
        case BC_LOAD_ERR_STRING:
            {
                const char *message;
                message = vm_error_string(vm->last_error);
                if (!b32_value_set_string(&value, message,
                                          (unsigned long)strlen(message))) {
                    vm_fail(vm, VM_ERROR_OUT_OF_MEMORY, current_pc);
                } else {
                    (void)push_value(vm, &value, current_pc);
                }
                b32_value_destroy(&value);
            }
            break;
        case BC_PRINT_VALUE:
            (void)vm_print_value(vm, instruction, current_pc);
            break;
        case BC_INPUT_VALUE:
            (void)vm_input_value(vm, instruction, current_pc);
            break;
        case BC_OPEN_FILE:
            (void)vm_open_file(vm, instruction, current_pc);
            break;
        case BC_CLOSE_FILE:
            if ((instruction->auxiliary & 0x1UL) != 0UL) {
                unsigned long file_index;
                for (file_index = 1UL;
                     file_index <= B32_VM_MAX_FILE_CHANNELS; file_index++) {
                    if (vm->file_channels[file_index - 1UL].is_open &&
                        !vm_close_file(vm, file_index, current_pc)) {
                        break;
                    }
                }
            } else {
                (void)vm_close_file(vm, instruction->operand, current_pc);
            }
            break;
        case BC_GET_VALUE:
            (void)vm_get_binary_value(vm, instruction, current_pc);
            break;
        case BC_PUT_VALUE:
            (void)vm_put_binary_value(vm, instruction, current_pc);
            break;
        case BC_EOF_FILE:
            (void)vm_file_eof(vm, current_pc);
            break;
        case BC_CALL_INTRINSIC:
            (void)vm_execute_intrinsic(vm, instruction, current_pc);
            break;
        case BC_READ_DATA:
            (void)vm_read_data_item(vm, instruction, current_pc);
            break;
        case BC_RESTORE_DATA:
            if (instruction->operand > vm->bytecode->data_count) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                vm->data_index = instruction->operand;
            }
            break;
        case BC_RANDOMIZE:
            if (instruction->operand == 1UL) {
                if (!pop_integer(vm, &integer, current_pc)) {
                    break;
                }
                vm->random_state = ((unsigned long)integer) & 0x7fffffffUL;
                if (vm->random_state == 0UL) {
                    vm->random_state = 1UL;
                }
            } else if (instruction->operand == 0UL) {
                unsigned long seed;
                if (!b32_clock_get_seed(&vm->clock_service, &seed)) {
                    vm_fail(vm, VM_ERROR_CLOCK, current_pc);
                } else {
                    vm->random_state = seed & 0x7fffffffUL;
                    if (vm->random_state == 0UL) {
                        vm->random_state = 1UL;
                    }
                }
            } else {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            }
            break;
        case BC_SET_ERROR_HANDLER:
            if ((instruction->auxiliary & 1UL) != 0UL) {
                vm_error_context_clear(&vm->error_context);
            } else if (instruction->operand >=
                       vm->bytecode->instruction_count) {
                vm_fail(vm, VM_ERROR_INVALID_BYTECODE, current_pc);
            } else {
                (void)vm_set_error_handler(vm, instruction->operand,
                                           current_pc);
            }
            break;
        case BC_RESUME:
            (void)vm_resume_error(vm, 0, 0UL, current_pc);
            break;
        case BC_RESUME_NEXT:
            (void)vm_resume_error(vm, 1, 0UL, current_pc);
            break;
        case BC_RESUME_TO:
            (void)vm_resume_error(vm, 2, instruction->operand, current_pc);
            break;
        case BC_PRINT_NEWLINE:
            if ((instruction->auxiliary & B32_PRINT_TO_FILE) != 0UL) {
                (void)vm_file_write(vm, instruction->operand,
                                    (const unsigned char *)"\n", 1UL,
                                    current_pc);
            } else if (!b32_console_newline(&vm->console)) {
                vm_fail(vm, VM_ERROR_CONSOLE, current_pc);
            }
            break;
        case BC_CLEAR_SCREEN:
            if (!b32_video_clear(&vm->video)) {
                vm_fail(vm, VM_ERROR_VIDEO, current_pc);
            }
            break;
        case BC_LOCATE:
            if (pop_integer(vm, &integer, current_pc)) {
                long column;
                column = integer;
                if (!pop_integer(vm, &integer, current_pc)) {
                    break;
                }
                if (integer < 1L || column < 1L) {
                    vm_fail(vm, VM_ERROR_INVALID_VIDEO_PARAMETER, current_pc);
                } else if (!b32_video_locate(&vm->video,
                            (unsigned long)integer,
                            (unsigned long)column)) {
                    vm_fail(vm, VM_ERROR_VIDEO, current_pc);
                }
            }
            break;
        case BC_SET_COLOR:
            if (pop_integer(vm, &integer, current_pc)) {
                long background;
                background = integer;
                if (!pop_integer(vm, &integer, current_pc)) {
                    break;
                }
                if (integer < 0L || integer > 15L ||
                    background < 0L || background > 15L) {
                    vm_fail(vm, VM_ERROR_INVALID_VIDEO_PARAMETER, current_pc);
                } else if (!b32_video_set_color(&vm->video,
                                                (int)integer,
                                                (int)background)) {
                    vm_fail(vm, VM_ERROR_VIDEO, current_pc);
                }
            }
            break;
        case BC_SCREEN_WIDTH:
        case BC_SCREEN_HEIGHT:
            {
                unsigned long rows;
                unsigned long columns;
                unsigned long dimension;

                rows = 0UL;
                columns = 0UL;
                if (!b32_video_get_size(&vm->video, &rows, &columns)) {
                    vm_fail(vm, VM_ERROR_VIDEO, current_pc);
                } else {
                    dimension = (instruction->opcode == BC_SCREEN_WIDTH) ?
                                columns : rows;
                    if (dimension > (unsigned long)B32_I32_MAX) {
                        vm_fail(vm, VM_ERROR_INVALID_VIDEO_PARAMETER,
                                current_pc);
                    } else {
                        (void)push_integer(vm, (long)dimension, current_pc);
                    }
                }
            }
            break;
        default:
            vm_fail(vm, VM_ERROR_UNSUPPORTED_OPCODE, current_pc);
            break;
    }
    return vm->error == VM_ERROR_NONE;
}

void vm_init(B32_VM *vm, const B32_BYTECODE *bytecode,
             const B32_CONSOLE *console)
{
    unsigned long i;

    if (vm == (B32_VM *)0) {
        return;
    }
    memset(vm, 0, sizeof(B32_VM));
    vm->bytecode = bytecode;
    vm->status = VM_STATUS_READY;
    vm->step_limit = 0UL;   /* 0 = sem limite */
    vm->random_state = 1UL;
    b32_stack_init(&vm->stack, 65536UL);
    if (console != (const B32_CONSOLE *)0) {
        vm->console = *console;
    }
    if (bytecode != (const B32_BYTECODE *)0 &&
        bytecode->main_temporary_count > 0UL) {
        if (bytecode->main_temporary_count >
            (unsigned long)(~0UL) / (unsigned long)sizeof(B32_VALUE)) {
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return;
        }
        vm->temporaries = (B32_VALUE *)b32_memory_alloc(
            bytecode->main_temporary_count * (unsigned long)sizeof(B32_VALUE));
        if (vm->temporaries == (B32_VALUE *)0) {
            vm->error = VM_ERROR_OUT_OF_MEMORY;
            vm->status = VM_STATUS_ERROR;
            return;
        }
        vm->temporary_count = bytecode->main_temporary_count;
        for (i = 0UL; i < vm->temporary_count; i++) {
            b32_value_init(&vm->temporaries[i]);
            b32_value_set_integer(&vm->temporaries[i], 0L);
        }
    }
}

void vm_set_step_limit(B32_VM *vm, unsigned long step_limit)
{
    if (vm != (B32_VM *)0) {
        vm->step_limit = step_limit;
    }
}

void vm_set_video(B32_VM *vm, const B32_VIDEO *video)
{
    if (vm != (B32_VM *)0) {
        if (video != (const B32_VIDEO *)0) {
            vm->video = *video;
        } else {
            memset(&vm->video, 0, sizeof(B32_VIDEO));
        }
    }
}

void vm_set_filesystem(B32_VM *vm, const B32_FILESYSTEM *filesystem)
{
    if (vm != (B32_VM *)0) {
        if (filesystem != (const B32_FILESYSTEM *)0) {
            vm->filesystem = *filesystem;
        } else {
            memset(&vm->filesystem, 0, sizeof(B32_FILESYSTEM));
        }
    }
}

void vm_set_clock(B32_VM *vm, const B32_CLOCK *clock_service)
{
    if (vm != (B32_VM *)0) {
        if (clock_service != (const B32_CLOCK *)0) {
            vm->clock_service = *clock_service;
        } else {
            memset(&vm->clock_service, 0, sizeof(B32_CLOCK));
        }
    }
}

void vm_set_keyboard(B32_VM *vm, const B32_KEYBOARD *keyboard)
{
    if (vm != (B32_VM *)0) {
        if (keyboard != (const B32_KEYBOARD *)0) {
            vm->keyboard = *keyboard;
        } else {
            memset(&vm->keyboard, 0, sizeof(B32_KEYBOARD));
        }
    }
}

int vm_run(B32_VM *vm)
{
    if (vm == (B32_VM *)0 || vm->bytecode == (const B32_BYTECODE *)0 ||
        vm->status == VM_STATUS_ERROR || vm->status == VM_STATUS_HALTED ||
        vm->status == VM_STATUS_STOPPED) {
        return 0;
    }
    vm->status = VM_STATUS_RUNNING;
    while (vm->status == VM_STATUS_RUNNING && vm->error == VM_ERROR_NONE) {
        if (vm->step_limit != 0UL && vm->steps >= vm->step_limit) {
            vm_fail(vm, VM_ERROR_STEP_LIMIT, vm->pc);
            break;
        }
        vm->steps++;
        if (!vm_execute_one(vm)) {
            break;
        }
    }
    return (vm->status == VM_STATUS_HALTED ||
            vm->status == VM_STATUS_STOPPED);
}

static int vm_debug_execute_one(B32_VM *vm)
{
    if (vm->step_limit != 0UL && vm->steps >= vm->step_limit) {
        vm_fail(vm, VM_ERROR_STEP_LIMIT, vm->pc);
        return 0;
    }
    vm->steps++;
    return vm_execute_one(vm);
}

int vm_debug_next_statement(B32_VM *vm, unsigned long *line,
                            unsigned long *column)
{
    const B32_INSTRUCTION *instruction;

    if (vm == (B32_VM *)0 || vm->bytecode == (const B32_BYTECODE *)0 ||
        vm->status == VM_STATUS_ERROR || vm->status == VM_STATUS_HALTED ||
        vm->status == VM_STATUS_STOPPED) {
        return 0;
    }
    if (vm->status == VM_STATUS_READY) {
        vm->status = VM_STATUS_RUNNING;
    }
    while (vm->status == VM_STATUS_RUNNING && vm->error == VM_ERROR_NONE) {
        if (vm->pc >= vm->bytecode->instruction_count) {
            vm_fail(vm, VM_ERROR_INVALID_BYTECODE, vm->pc);
            return 0;
        }
        instruction = &vm->bytecode->instructions[vm->pc];
        if (instruction->opcode == BC_STATEMENT_BEGIN) {
            if (line != (unsigned long *)0) {
                *line = instruction->line;
            }
            if (column != (unsigned long *)0) {
                *column = instruction->column;
            }
            return 1;
        }
        if (!vm_debug_execute_one(vm)) {
            return 0;
        }
    }
    return 0;
}

int vm_debug_step_statement(B32_VM *vm)
{
    int started;
    const B32_INSTRUCTION *instruction;

    if (vm == (B32_VM *)0 ||
        !vm_debug_next_statement(vm, (unsigned long *)0,
                                 (unsigned long *)0)) {
        return 0;
    }
    started = 0;
    while (vm->status == VM_STATUS_RUNNING && vm->error == VM_ERROR_NONE) {
        if (vm->pc >= vm->bytecode->instruction_count) {
            vm_fail(vm, VM_ERROR_INVALID_BYTECODE, vm->pc);
            return 0;
        }
        instruction = &vm->bytecode->instructions[vm->pc];
        if (instruction->opcode == BC_STATEMENT_BEGIN && started) {
            return 1;
        }
        if (instruction->opcode == BC_STATEMENT_BEGIN) {
            started = 1;
        }
        if (!vm_debug_execute_one(vm)) {
            break;
        }
    }
    return vm->status == VM_STATUS_HALTED ||
           vm->status == VM_STATUS_STOPPED;
}

int vm_debug_step_over_statement(B32_VM *vm)
{
    unsigned long initial_depth;

    if (vm == (B32_VM *)0) {
        return 0;
    }
    initial_depth = vm->call_depth;
    if (!vm_debug_step_statement(vm)) {
        return vm->status == VM_STATUS_HALTED ||
               vm->status == VM_STATUS_STOPPED;
    }
    while (vm->status == VM_STATUS_RUNNING && vm->error == VM_ERROR_NONE &&
           vm->call_depth > initial_depth) {
        if (!vm_debug_step_statement(vm)) {
            break;
        }
    }
    return vm->status != VM_STATUS_ERROR;
}

int vm_debug_step_out(B32_VM *vm)
{
    unsigned long target_depth;

    if (vm == (B32_VM *)0 || vm->call_depth == 0UL) {
        return 0;
    }
    target_depth = vm->call_depth - 1UL;
    while (vm->status == VM_STATUS_RUNNING && vm->error == VM_ERROR_NONE &&
           vm->call_depth > target_depth) {
        if (!vm_debug_step_statement(vm)) {
            break;
        }
    }
    return vm->error == VM_ERROR_NONE && vm->call_depth <= target_depth;
}

unsigned long vm_debug_get_call_depth(const B32_VM *vm)
{
    return (vm != (const B32_VM *)0) ? vm->call_depth : 0UL;
}

int vm_debug_get_call_frame(const B32_VM *vm, unsigned long index,
                            const char **name, unsigned long *name_length,
                            unsigned long *line, unsigned long *column,
                            int *is_function)
{
    const B32_VM_CALL_FRAME *frame;
    const B32_PROCEDURE_INFO *procedure;
    unsigned long frame_index;
    unsigned long location_pc;
    const B32_INSTRUCTION *instruction;

    if (vm == (const B32_VM *)0 || vm->bytecode == (const B32_BYTECODE *)0 ||
        index > vm->call_depth) {
        return 0;
    }
    if (index == vm->call_depth) {
        if (name != (const char **)0) {
            *name = "<main>";
        }
        if (name_length != (unsigned long *)0) {
            *name_length = 6UL;
        }
        if (line != (unsigned long *)0) {
            *line = 0UL;
        }
        if (column != (unsigned long *)0) {
            *column = 0UL;
        }
        if (is_function != (int *)0) {
            *is_function = 0;
        }
        return 1;
    }
    frame_index = vm->call_depth - 1UL - index;
    frame = &vm->call_frames[frame_index];
    if (frame->procedure_index >= vm->bytecode->procedure_count) {
        return 0;
    }
    procedure = &vm->bytecode->procedures[frame->procedure_index];
    if (name != (const char **)0) {
        *name = procedure->name;
    }
    if (name_length != (unsigned long *)0) {
        *name_length = procedure->name_length;
    }
    if (is_function != (int *)0) {
        *is_function = frame->is_function;
    }
    location_pc = vm->pc;
    if (index > 0UL && frame->return_pc > 0UL) {
        location_pc = frame->return_pc - 1UL;
    }
    if (location_pc < vm->bytecode->instruction_count) {
        instruction = &vm->bytecode->instructions[location_pc];
        if (line != (unsigned long *)0) {
            *line = instruction->line;
        }
        if (column != (unsigned long *)0) {
            *column = instruction->column;
        }
    } else {
        if (line != (unsigned long *)0) {
            *line = 0UL;
        }
        if (column != (unsigned long *)0) {
            *column = 0UL;
        }
    }
    return 1;
}

int vm_debug_get_variable(B32_VM *vm, const char *name,
                          unsigned long name_length, B32_VALUE *value,
                          int *is_array, long *lower_bound,
                          long *upper_bound)
{
    B32_VM_VARIABLE *variable;
    unsigned long index;

    if (vm == (B32_VM *)0 || name == (const char *)0 ||
        name_length == 0UL || value == (B32_VALUE *)0) {
        return 0;
    }
    variable = (B32_VM_VARIABLE *)0;
    if (vm->call_depth > 0UL) {
        if (vm_find_local(&vm->call_frames[vm->call_depth - 1UL],
                          name, name_length, &index)) {
            variable = &vm->call_frames[vm->call_depth - 1UL].locals[index];
        }
    }
    if (variable == (B32_VM_VARIABLE *)0 &&
        vm_find_global(vm, name, name_length, &index)) {
        variable = &vm->globals[index];
    }
    if (variable == (B32_VM_VARIABLE *)0) {
        return 0;
    }
    b32_value_destroy(value);
    b32_value_init(value);
    if (is_array != (int *)0) {
        *is_array = variable->is_array;
    }
    if (variable->is_array) {
        if (variable->array == (B32_ARRAY *)0) {
            return 0;
        }
        if (lower_bound != (long *)0) {
            *lower_bound = variable->array->lower_bound;
        }
        if (upper_bound != (long *)0) {
            *upper_bound = variable->array->upper_bound;
        }
        return b32_value_set_array_reference(value, variable->array);
    }
    if (lower_bound != (long *)0) {
        *lower_bound = 0L;
    }
    if (upper_bound != (long *)0) {
        *upper_bound = -1L;
    }
    return b32_value_copy(value, &variable->value);
}

int vm_debug_get_array_element(B32_VM *vm, const char *name,
                               unsigned long name_length, long array_index,
                               B32_VALUE *value, long *lower_bound,
                               long *upper_bound)
{
    B32_VM_VARIABLE *variable;
    B32_ARRAY_ITEM const *item;
    unsigned long index;

    if (vm == (B32_VM *)0 || name == (const char *)0 ||
        name_length == 0UL || value == (B32_VALUE *)0) {
        return 0;
    }
    variable = (B32_VM_VARIABLE *)0;
    if (vm->call_depth > 0UL &&
        vm_find_local(&vm->call_frames[vm->call_depth - 1UL],
                      name, name_length, &index)) {
        variable = &vm->call_frames[vm->call_depth - 1UL].locals[index];
    }
    if (variable == (B32_VM_VARIABLE *)0 &&
        vm_find_global(vm, name, name_length, &index)) {
        variable = &vm->globals[index];
    }
    if (variable == (B32_VM_VARIABLE *)0 || !variable->is_array ||
        variable->array == (B32_ARRAY *)0) {
        return 0;
    }
    item = b32_array_get(variable->array, array_index);
    if (item == (B32_ARRAY_ITEM const *)0) {
        return 0;
    }
    b32_value_destroy(value);
    b32_value_init(value);
    if (lower_bound != (long *)0) {
        *lower_bound = variable->array->lower_bound;
    }
    if (upper_bound != (long *)0) {
        *upper_bound = variable->array->upper_bound;
    }
    if (variable->array->element_type == B32_TYPE_INTEGER) {
        return b32_value_set_integer(value, item->integer);
    }
    if (variable->array->element_type == B32_TYPE_DOUBLE) {
        return b32_value_set_double(value, item->real);
    }
    return b32_value_set_string(value, item->string,
                                item->string_length);
}

void vm_debug_stop(B32_VM *vm)
{
    if (vm != (B32_VM *)0 &&
        vm->status != VM_STATUS_HALTED && vm->status != VM_STATUS_ERROR) {
        vm->status = VM_STATUS_STOPPED;
    }
}

void vm_destroy(B32_VM *vm)
{
    unsigned long i;

    if (vm == (B32_VM *)0) {
        return;
    }
    for (i = 0UL; i < B32_VM_MAX_FILE_CHANNELS; i++) {
        if (vm->file_channels[i].is_open &&
            vm->file_channels[i].handle != (void *)0) {
            (void)b32_fs_close(&vm->filesystem,
                               vm->file_channels[i].handle);
            memset(&vm->file_channels[i], 0,
                   sizeof(vm->file_channels[i]));
        }
    }
    for (i = 0UL; i < vm->global_count; i++) {
        b32_memory_free(vm->globals[i].name);
        b32_value_destroy(&vm->globals[i].value);
        b32_array_release(vm->globals[i].array);
    }
    b32_memory_free(vm->globals);
    for (i = 0UL; i < vm->temporary_count; i++) {
        b32_value_destroy(&vm->temporaries[i]);
    }
    b32_memory_free(vm->temporaries);
    b32_memory_free(vm->gosub_returns);
    for (i = 0UL; i < vm->call_depth; i++) {
        vm_frame_destroy(&vm->call_frames[i]);
    }
    b32_memory_free(vm->call_frames);
    for (i = 0UL; i < vm->suspended_frame_count; i++) {
        vm_frame_destroy(&vm->suspended_frames[i]);
    }
    b32_memory_free(vm->suspended_frames);
    b32_memory_free(vm->suspended_gosubs);
    vm_error_context_clear(&vm->error_context);
    vm_values_destroy(vm->statement_stack, vm->statement_stack_count);
    vm_values_destroy(vm->resume_stack, vm->resume_stack_count);
    b32_stack_destroy(&vm->stack);
    vm_clear_input_line(vm);
    memset(vm, 0, sizeof(B32_VM));
}

const char *vm_error_string(B32_VM_ERROR error)
{
    switch (error) {
        case VM_ERROR_NONE: return "no VM error";
        case VM_ERROR_OUT_OF_MEMORY: return "out of memory";
        case VM_ERROR_STACK_OVERFLOW: return "value stack overflow";
        case VM_ERROR_STACK_UNDERFLOW: return "value stack underflow";
        case VM_ERROR_INTEGER_OVERFLOW: return "32-bit integer overflow";
        case VM_ERROR_DIVISION_BY_ZERO: return "division by zero";
        case VM_ERROR_INVALID_TYPE: return "invalid value type";
        case VM_ERROR_INVALID_BYTECODE: return "invalid bytecode";
        case VM_ERROR_UNSUPPORTED_OPCODE: return "opcode not implemented in this VM stage";
        case VM_ERROR_CONSOLE: return "console operation failed";
        case VM_ERROR_STEP_LIMIT: return "instruction step limit exceeded";
        case VM_ERROR_NEGATIVE_EXPONENT:
            return "negative exponent is not supported for INTEGER power";
        case VM_ERROR_CALL_STACK_OVERFLOW:
            return "procedure call stack overflow";
        case VM_ERROR_RETURN_MISMATCH:
            return "RETURN does not match active call context";
        case VM_ERROR_ARRAY_BOUNDS: return "array index out of bounds";
        case VM_ERROR_INVALID_ARRAY_BOUND: return "invalid array upper bound";
        case VM_ERROR_NOT_ARRAY: return "variable is not a declared array";
        case VM_ERROR_INPUT_UNAVAILABLE: return "console input is not available";
        case VM_ERROR_INPUT_EOF: return "end of input while reading a value";
        case VM_ERROR_INPUT_FORMAT: return "invalid input format";
        case VM_ERROR_VIDEO: return "video operation failed or is unavailable";
        case VM_ERROR_INVALID_VIDEO_PARAMETER:
            return "invalid video coordinate, color or dimension";
        case VM_ERROR_FILESYSTEM: return "filesystem operation failed";
        case VM_ERROR_FILE_CHANNEL: return "invalid or unopened file channel";
        case VM_ERROR_FILE_EOF: return "unexpected end of file";
        case VM_ERROR_FILE_FORMAT: return "invalid binary file data or filename";
        case VM_ERROR_INVALID_FILE_POSITION:
            return "file positions are one-based and must be positive";
        case VM_ERROR_RESUME_WITHOUT_ERROR:
            return "RESUME used without an active error handler";
        case VM_ERROR_INVALID_ERROR_HANDLER_STATE:
            return "invalid error-handler or RESUME state";
        case VM_ERROR_INVALID_INTRINSIC_ARGUMENT:
            return "invalid intrinsic function argument";
        case VM_ERROR_NUMERIC_CONVERSION:
            return "string does not contain a valid 32-bit integer";
        case VM_ERROR_OUT_OF_DATA: return "READ has exhausted the DATA items";
        case VM_ERROR_DATA_TYPE: return "DATA item type does not match READ target";
        case VM_ERROR_CLOCK: return "clock service is unavailable or failed";
        case VM_ERROR_DOUBLE_RANGE:
            return "DOUBLE overflow or invalid result";
        default: return "unknown VM error";
    }
}
