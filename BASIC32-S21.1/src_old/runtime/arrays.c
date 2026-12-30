#include "arrays.h"

#include "memory.h"

#include <string.h>

static char *array_copy_text(const char *text, unsigned long length)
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

B32_ARRAY *b32_array_create_bounds(B32_VALUE_TYPE element_type,
                                   long lower_bound, long upper_bound)
{
    B32_ARRAY *array;
    unsigned long count;
    unsigned long lower;
    unsigned long upper;

    if ((element_type != B32_TYPE_INTEGER &&
         element_type != B32_TYPE_DOUBLE &&
         element_type != B32_TYPE_STRING) ||
        (lower_bound != 0L && lower_bound != 1L) ||
        upper_bound < lower_bound || upper_bound > 2147483647L) {
        return (B32_ARRAY *)0;
    }
    lower = (unsigned long)lower_bound;
    upper = (unsigned long)upper_bound;
    count = upper - lower + 1UL;
    if (count > (unsigned long)(~0UL) /
                (unsigned long)sizeof(B32_ARRAY_ITEM)) {
        return (B32_ARRAY *)0;
    }
    array = (B32_ARRAY *)b32_memory_alloc((unsigned long)sizeof(B32_ARRAY));
    if (array == (B32_ARRAY *)0) {
        return (B32_ARRAY *)0;
    }
    memset(array, 0, sizeof(B32_ARRAY));
    array->items = (B32_ARRAY_ITEM *)b32_memory_alloc(
        count * (unsigned long)sizeof(B32_ARRAY_ITEM));
    if (array->items == (B32_ARRAY_ITEM *)0) {
        b32_memory_free(array);
        return (B32_ARRAY *)0;
    }
    memset(array->items, 0, (size_t)(count * sizeof(B32_ARRAY_ITEM)));
    array->element_type = element_type;
    array->lower_bound = lower_bound;
    array->upper_bound = upper_bound;
    array->count = count;
    array->reference_count = 1UL;
    return array;
}

B32_ARRAY *b32_array_create(B32_VALUE_TYPE element_type,
                            unsigned long upper_bound)
{
    if (upper_bound > 2147483647UL) {
        return (B32_ARRAY *)0;
    }
    return b32_array_create_bounds(element_type, 0L, (long)upper_bound);
}

int b32_array_retain(B32_ARRAY *array)
{
    if (array == (B32_ARRAY *)0 ||
        array->reference_count == (unsigned long)(~0UL)) {
        return 0;
    }
    array->reference_count++;
    return 1;
}

void b32_array_release(B32_ARRAY *array)
{
    unsigned long i;

    if (array == (B32_ARRAY *)0) {
        return;
    }
    if (array->reference_count > 1UL) {
        array->reference_count--;
        return;
    }
    for (i = 0UL; i < array->count; i++) {
        b32_memory_free(array->items[i].string);
    }
    b32_memory_free(array->items);
    memset(array, 0, sizeof(B32_ARRAY));
    b32_memory_free(array);
}

const B32_ARRAY_ITEM *b32_array_get(const B32_ARRAY *array, long index)
{
    if (array == (const B32_ARRAY *)0 || index < array->lower_bound ||
        index > array->upper_bound) {
        return (const B32_ARRAY_ITEM *)0;
    }
    return &array->items[(unsigned long)(index - array->lower_bound)];
}

int b32_array_set_integer(B32_ARRAY *array, long index, long value)
{
    B32_ARRAY_ITEM *item;

    if (array == (B32_ARRAY *)0 || array->element_type != B32_TYPE_INTEGER ||
        index < array->lower_bound || index > array->upper_bound ||
        value < (-2147483647L - 1L) || value > 2147483647L) {
        return 0;
    }
    item = &array->items[(unsigned long)(index - array->lower_bound)];
    b32_memory_free(item->string);
    item->string = (char *)0;
    item->string_length = 0UL;
    item->integer = value;
    return 1;
}

int b32_array_set_double(B32_ARRAY *array, long index, double value)
{
    B32_ARRAY_ITEM *item;

    if (array == (B32_ARRAY *)0 || array->element_type != B32_TYPE_DOUBLE ||
        index < array->lower_bound || index > array->upper_bound ||
        value != value) {
        return 0;
    }
    item = &array->items[(unsigned long)(index - array->lower_bound)];
    b32_memory_free(item->string);
    item->string = (char *)0;
    item->string_length = 0UL;
    item->integer = 0L;
    item->real = value;
    return 1;
}

int b32_array_set_string(B32_ARRAY *array, long index,
                          const char *text, unsigned long length)
{
    B32_ARRAY_ITEM *item;
    char *copy;

    if (array == (B32_ARRAY *)0 || array->element_type != B32_TYPE_STRING ||
        index < array->lower_bound || index > array->upper_bound ||
        (text == (const char *)0 && length != 0UL)) {
        return 0;
    }
    copy = array_copy_text((text != (const char *)0) ? text : "", length);
    if (copy == (char *)0) {
        return 0;
    }
    item = &array->items[(unsigned long)(index - array->lower_bound)];
    b32_memory_free(item->string);
    item->string = copy;
    item->string_length = length;
    item->integer = 0L;
    return 1;
}
