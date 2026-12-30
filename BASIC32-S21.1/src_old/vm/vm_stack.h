#ifndef BASIC32_VM_STACK_H
#define BASIC32_VM_STACK_H

#include "codegen.h"

struct B32_ARRAY;

typedef struct {
    B32_VALUE_TYPE type;
    long integer;
    double real;
    char *string;
    unsigned long string_length;
    struct B32_ARRAY *array_reference;
} B32_VALUE;

typedef struct {
    B32_VALUE *items;
    unsigned long count;
    unsigned long capacity;
    unsigned long limit;
} B32_VALUE_STACK;

void b32_value_init(B32_VALUE *value);
void b32_value_destroy(B32_VALUE *value);
int b32_value_set_integer(B32_VALUE *value, long integer);
int b32_value_set_double(B32_VALUE *value, double real);
int b32_value_set_string(B32_VALUE *value, const char *text,
                         unsigned long length);
int b32_value_set_array_reference(B32_VALUE *value,
                                  struct B32_ARRAY *array);
int b32_value_copy(B32_VALUE *destination, const B32_VALUE *source);

void b32_stack_init(B32_VALUE_STACK *stack, unsigned long limit);
int b32_stack_push(B32_VALUE_STACK *stack, const B32_VALUE *value);
int b32_stack_pop(B32_VALUE_STACK *stack, B32_VALUE *value);
const B32_VALUE *b32_stack_peek(const B32_VALUE_STACK *stack,
                                unsigned long depth);
void b32_stack_clear(B32_VALUE_STACK *stack);
void b32_stack_destroy(B32_VALUE_STACK *stack);

#endif
