#include <stdio.h>
#include <string.h>

#include "arrays.h"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void test_integer_array_defaults_and_bounds(void)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;

    tests_run++;
    array = b32_array_create(B32_TYPE_INTEGER, 2UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("integer array defaults", "array creation failed");
        return;
    }
    if (array->count != 3UL || array->upper_bound != 2UL) {
        fail_test("integer array defaults", "upper bound was not inclusive");
    }
    item = b32_array_get(array, 0L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->integer != 0L) {
        fail_test("integer array defaults", "integer elements did not start at zero");
    }
    if (b32_array_get(array, -1L) != (const B32_ARRAY_ITEM *)0 ||
        b32_array_get(array, 3L) != (const B32_ARRAY_ITEM *)0) {
        fail_test("integer array defaults", "out-of-range lookup was accepted");
    }
    b32_array_release(array);
}

static void test_integer_array_set_get(void)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;

    tests_run++;
    array = b32_array_create(B32_TYPE_INTEGER, 4UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("integer array set/get", "array creation failed");
        return;
    }
    if (!b32_array_set_integer(array, 4L, 2147483647L)) {
        fail_test("integer array set/get", "valid upper-bound write failed");
    }
    item = b32_array_get(array, 4L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->integer != 2147483647L) {
        fail_test("integer array set/get", "stored integer was incorrect");
    }
    b32_array_release(array);
}

static void test_double_array_defaults_and_set_get(void)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;

    tests_run++;
    array = b32_array_create(B32_TYPE_DOUBLE, 2UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("DOUBLE array", "array creation failed");
        return;
    }
    item = b32_array_get(array, 0L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->real != 0.0) {
        fail_test("DOUBLE array", "elements did not start at 0.0");
    }
    if (!b32_array_set_double(array, 2L, 2.125)) {
        fail_test("DOUBLE array", "valid DOUBLE write failed");
    }
    item = b32_array_get(array, 2L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->real != 2.125) {
        fail_test("DOUBLE array", "stored DOUBLE value was incorrect");
    }
    if (b32_array_set_integer(array, 1L, 7L)) {
        fail_test("DOUBLE array", "INTEGER setter bypassed type enforcement");
    }
    b32_array_release(array);
}

static void test_string_array_defaults_and_set_get(void)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;

    tests_run++;
    array = b32_array_create(B32_TYPE_STRING, 1UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("string array", "array creation failed");
        return;
    }
    item = b32_array_get(array, 0L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->string_length != 0UL) {
        fail_test("string array", "string elements did not start empty");
    }
    if (!b32_array_set_string(array, 1L, "BASIC", 5UL)) {
        fail_test("string array", "string write failed");
    }
    item = b32_array_get(array, 1L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->string == (char *)0 ||
        item->string_length != 5UL || strcmp(item->string, "BASIC") != 0) {
        fail_test("string array", "stored string was incorrect");
    }
    b32_array_release(array);
}

static void test_array_type_is_enforced(void)
{
    B32_ARRAY *array;

    tests_run++;
    array = b32_array_create(B32_TYPE_INTEGER, 0UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("array type enforcement", "array creation failed");
        return;
    }
    if (b32_array_set_string(array, 0L, "X", 1UL)) {
        fail_test("array type enforcement", "string write to integer array succeeded");
    }
    b32_array_release(array);
}

static void test_array_reference_count(void)
{
    B32_ARRAY *array;

    tests_run++;
    array = b32_array_create(B32_TYPE_INTEGER, 0UL);
    if (array == (B32_ARRAY *)0) {
        fail_test("array reference count", "array creation failed");
        return;
    }
    if (!b32_array_retain(array) || array->reference_count != 2UL) {
        fail_test("array reference count", "retain did not increment count");
    }
    b32_array_release(array);
    if (array->reference_count != 1UL) {
        fail_test("array reference count", "release did not decrement count");
    }
    b32_array_release(array);
}

static void test_invalid_array_type(void)
{
    tests_run++;
    if (b32_array_create(B32_TYPE_DYNAMIC, 1UL) != (B32_ARRAY *)0) {
        fail_test("invalid array type", "dynamic array type was accepted");
    }
}


static void test_array_with_one_based_bounds(void)
{
    B32_ARRAY *array;
    const B32_ARRAY_ITEM *item;

    tests_run++;
    array = b32_array_create_bounds(B32_TYPE_INTEGER, 1L, 3L);
    if (array == (B32_ARRAY *)0) {
        fail_test("one-based array bounds", "array creation failed");
        return;
    }
    if (array->count != 3UL || array->lower_bound != 1L ||
        array->upper_bound != 3L ||
        b32_array_get(array, 0L) != (const B32_ARRAY_ITEM *)0) {
        fail_test("one-based array bounds", "lower or upper bound is incorrect");
    }
    if (!b32_array_set_integer(array, 1L, 111L) ||
        !b32_array_set_integer(array, 3L, 333L)) {
        fail_test("one-based array bounds", "valid one-based write failed");
    }
    item = b32_array_get(array, 3L);
    if (item == (const B32_ARRAY_ITEM *)0 || item->integer != 333L) {
        fail_test("one-based array bounds", "one-based read returned wrong value");
    }
    b32_array_release(array);
}

int main(void)
{
    test_integer_array_defaults_and_bounds();
    test_integer_array_set_get();
    test_double_array_defaults_and_set_get();
    test_string_array_defaults_and_set_get();
    test_array_type_is_enforced();
    test_array_reference_count();
    test_invalid_array_type();
    test_array_with_one_based_bounds();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu array test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu array test groups completed.\n", tests_run);
    return 0;
}
