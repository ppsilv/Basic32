#include "vm_stack.h"

#include "memory.h"
#include "arrays.h"

#include <string.h>

static char *stack_copy_text(const char *text, unsigned long length)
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

void b32_value_init(B32_VALUE *value)
{
    if (value != (B32_VALUE *)0) {
        memset(value, 0, sizeof(B32_VALUE));
        value->type = B32_TYPE_INTEGER;
    }
}

void b32_value_destroy(B32_VALUE *value)
{
    if (value != (B32_VALUE *)0) {
        b32_memory_free(value->string);
        b32_array_release(value->array_reference);
        memset(value, 0, sizeof(B32_VALUE));
        value->type = B32_TYPE_INTEGER;
    }
}

int b32_value_set_integer(B32_VALUE *value, long integer)
{
    if (value == (B32_VALUE *)0) {
        return 0;
    }
    b32_memory_free(value->string);
    b32_array_release(value->array_reference);
    value->array_reference = (B32_ARRAY *)0;
    value->string = (char *)0;
    value->string_length = 0UL;
    value->type = B32_TYPE_INTEGER;
    value->integer = integer;
    return 1;
}

int b32_value_set_double(B32_VALUE *value, double real)
{
    if (value == (B32_VALUE *)0) {
        return 0;
    }
    b32_memory_free(value->string);
    b32_array_release(value->array_reference);
    value->array_reference = (B32_ARRAY *)0;
    value->string = (char *)0;
    value->string_length = 0UL;
    value->type = B32_TYPE_DOUBLE;
    value->integer = 0L;
    value->real = real;
    return 1;
}

int b32_value_set_string(B32_VALUE *value, const char *text,
                         unsigned long length)
{
    char *copy;

    if (value == (B32_VALUE *)0 ||
        (text == (const char *)0 && length != 0UL)) {
        return 0;
    }
    copy = stack_copy_text((text != (const char *)0) ? text : "", length);
    if (copy == (char *)0) {
        return 0;
    }
    b32_memory_free(value->string);
    b32_array_release(value->array_reference);
    value->array_reference = (B32_ARRAY *)0;
    value->string = copy;
    value->string_length = length;
    value->type = B32_TYPE_STRING;
    value->integer = 0L;
    return 1;
}

int b32_value_set_array_reference(B32_VALUE *value, B32_ARRAY *array)
{
    if (value == (B32_VALUE *)0 || array == (B32_ARRAY *)0 ||
        !b32_array_retain(array)) {
        return 0;
    }
    b32_memory_free(value->string);
    b32_array_release(value->array_reference);
    value->string = (char *)0;
    value->string_length = 0UL;
    value->integer = 0L;
    value->array_reference = array;
    value->type = B32_TYPE_ARRAY_REFERENCE;
    return 1;
}

int b32_value_copy(B32_VALUE *destination, const B32_VALUE *source)
{
    if (destination == (B32_VALUE *)0 || source == (const B32_VALUE *)0) {
        return 0;
    }
    if (source->type == B32_TYPE_STRING) {
        return b32_value_set_string(destination, source->string,
                                    source->string_length);
    }
    if (source->type == B32_TYPE_ARRAY_REFERENCE) {
        return b32_value_set_array_reference(destination,
                                              source->array_reference);
    }
    if (source->type == B32_TYPE_DOUBLE) {
        return b32_value_set_double(destination, source->real);
    }
    return b32_value_set_integer(destination, source->integer);
}

void b32_stack_init(B32_VALUE_STACK *stack, unsigned long limit)
{
    if (stack != (B32_VALUE_STACK *)0) {
        memset(stack, 0, sizeof(B32_VALUE_STACK));
        stack->limit = (limit == 0UL) ? 65536UL : limit;
    }
}

static int stack_reserve(B32_VALUE_STACK *stack, unsigned long needed)
{
    B32_VALUE *items;
    unsigned long capacity;

    if (needed > stack->limit) {
        return 0;
    }
    if (needed <= stack->capacity) {
        return 1;
    }
    capacity = (stack->capacity == 0UL) ?
               ((stack->limit < 16UL) ? stack->limit : 16UL) :
               stack->capacity;
    while (capacity < needed) {
        if (capacity > stack->limit / 2UL) {
            capacity = stack->limit;
            break;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) / (unsigned long)sizeof(B32_VALUE)) {
        return 0;
    }
    items = (B32_VALUE *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_VALUE));
    if (items == (B32_VALUE *)0) {
        return 0;
    }
    memset(items, 0, (size_t)(capacity * sizeof(B32_VALUE)));
    if (stack->count > 0UL) {
        memcpy(items, stack->items,
               (size_t)(stack->count * sizeof(B32_VALUE)));
    }
    b32_memory_free(stack->items);
    stack->items = items;
    stack->capacity = capacity;
    return 1;
}

int b32_stack_push(B32_VALUE_STACK *stack, const B32_VALUE *value)
{
    B32_VALUE item;

    if (stack == (B32_VALUE_STACK *)0 || value == (const B32_VALUE *)0) {
        return 0;
    }
    /* Copy before a possible stack reallocation: value may point into items. */
    b32_value_init(&item);
    if (!b32_value_copy(&item, value)) {
        return 0;
    }
    if (stack->count == (unsigned long)(~0UL) ||
        !stack_reserve(stack, stack->count + 1UL)) {
        b32_value_destroy(&item);
        return 0;
    }
    stack->items[stack->count] = item;
    stack->count++;
    return 1;
}

int b32_stack_pop(B32_VALUE_STACK *stack, B32_VALUE *value)
{
    if (stack == (B32_VALUE_STACK *)0 || stack->count == 0UL) {
        return 0;
    }
    stack->count--;
    if (value != (B32_VALUE *)0) {
        b32_value_destroy(value);
        *value = stack->items[stack->count];
        memset(&stack->items[stack->count], 0, sizeof(B32_VALUE));
    } else {
        b32_value_destroy(&stack->items[stack->count]);
    }
    return 1;
}

const B32_VALUE *b32_stack_peek(const B32_VALUE_STACK *stack,
                                unsigned long depth)
{
    if (stack == (const B32_VALUE_STACK *)0 || depth >= stack->count) {
        return (const B32_VALUE *)0;
    }
    return &stack->items[stack->count - 1UL - depth];
}

void b32_stack_clear(B32_VALUE_STACK *stack)
{
    unsigned long i;

    if (stack == (B32_VALUE_STACK *)0) {
        return;
    }
    for (i = 0UL; i < stack->count; i++) {
        b32_value_destroy(&stack->items[i]);
    }
    stack->count = 0UL;
}

void b32_stack_destroy(B32_VALUE_STACK *stack)
{
    if (stack != (B32_VALUE_STACK *)0) {
        b32_stack_clear(stack);
        b32_memory_free(stack->items);
        memset(stack, 0, sizeof(B32_VALUE_STACK));
    }
}
