#ifndef BASIC32_ARRAYS_H
#define BASIC32_ARRAYS_H

#include "codegen.h"

/*
 * BASIC-32 runtime array storage.
 * Arrays use explicit inclusive lower and upper bounds. The legacy
 * b32_array_create() helper remains zero-based for existing callers.
 * This module is independent of the operating system.
 */

typedef struct {
    long integer;
    double real;
    char *string;
    unsigned long string_length;
} B32_ARRAY_ITEM;

typedef struct B32_ARRAY {
    B32_VALUE_TYPE element_type;
    long lower_bound;
    long upper_bound;
    unsigned long count;
    unsigned long reference_count;
    B32_ARRAY_ITEM *items;
} B32_ARRAY;

B32_ARRAY *b32_array_create(B32_VALUE_TYPE element_type,
                            unsigned long upper_bound);
B32_ARRAY *b32_array_create_bounds(B32_VALUE_TYPE element_type,
                                   long lower_bound, long upper_bound);
int b32_array_retain(B32_ARRAY *array);
void b32_array_release(B32_ARRAY *array);
const B32_ARRAY_ITEM *b32_array_get(const B32_ARRAY *array, long index);
int b32_array_set_integer(B32_ARRAY *array, long index, long value);
int b32_array_set_double(B32_ARRAY *array, long index, double value);
int b32_array_set_string(B32_ARRAY *array, long index,
                          const char *text, unsigned long length);

#endif
