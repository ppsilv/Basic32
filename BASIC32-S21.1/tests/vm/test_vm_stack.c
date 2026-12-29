#include <stdio.h>
#include <string.h>

#include "vm_stack.h"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void check(int condition, const char *name, const char *message)
{
    if (!condition) {
        failures++;
        printf("FAIL: %s: %s\n", name, message);
    }
}

static void test_integer_values(void)
{
    B32_VALUE value;
    B32_VALUE copy;

    tests_run++;
    b32_value_init(&value);
    b32_value_init(&copy);
    b32_value_set_integer(&value, -2147483647L - 1L);
    check(b32_value_copy(&copy, &value), "integer values", "copy failed");
    check(copy.type == B32_TYPE_INTEGER &&
          copy.integer == (-2147483647L - 1L),
          "integer values", "integer value changed during copy");
    b32_value_destroy(&copy);
    b32_value_destroy(&value);
}

static void test_string_values_are_independent(void)
{
    B32_VALUE value;
    B32_VALUE copy;

    tests_run++;
    b32_value_init(&value);
    b32_value_init(&copy);
    check(b32_value_set_string(&value, "BASIC", 5UL),
          "string value copy", "string allocation failed");
    check(b32_value_copy(&copy, &value),
          "string value copy", "string copy failed");
    check(copy.string != value.string && copy.string_length == 5UL &&
          memcmp(copy.string, "BASIC", 5U) == 0,
          "string value copy", "copy is not independent");
    b32_value_destroy(&copy);
    b32_value_destroy(&value);
}

static void test_stack_push_pop_and_peek(void)
{
    B32_VALUE_STACK stack;
    B32_VALUE value;
    B32_VALUE result;
    const B32_VALUE *top;

    tests_run++;
    b32_stack_init(&stack, 4UL);
    b32_value_init(&value);
    b32_value_init(&result);
    b32_value_set_integer(&value, 123L);
    check(b32_stack_push(&stack, &value), "stack push/pop", "push failed");
    top = b32_stack_peek(&stack, 0UL);
    check(top != (const B32_VALUE *)0 && top->integer == 123L,
          "stack push/pop", "peek returned wrong value");
    check(b32_stack_pop(&stack, &result), "stack push/pop", "pop failed");
    check(result.type == B32_TYPE_INTEGER && result.integer == 123L,
          "stack push/pop", "pop returned wrong value");
    check(stack.count == 0UL, "stack push/pop", "stack count is not zero");
    b32_value_destroy(&result);
    b32_value_destroy(&value);
    b32_stack_destroy(&stack);
}

static void test_stack_underflow_and_limit(void)
{
    B32_VALUE_STACK stack;
    B32_VALUE value;

    tests_run++;
    b32_stack_init(&stack, 1UL);
    b32_value_init(&value);
    check(!b32_stack_pop(&stack, &value),
          "stack underflow", "empty pop unexpectedly succeeded");
    b32_value_set_integer(&value, 1L);
    check(b32_stack_push(&stack, &value),
          "stack limit", "first push failed");
    check(!b32_stack_push(&stack, &value),
          "stack limit", "push beyond configured limit succeeded");
    b32_value_destroy(&value);
    b32_stack_destroy(&stack);
}

static void test_stack_clear_releases_items(void)
{
    B32_VALUE_STACK stack;
    B32_VALUE value;

    tests_run++;
    b32_stack_init(&stack, 8UL);
    b32_value_init(&value);
    b32_value_set_string(&value, "temporary", 9UL);
    check(b32_stack_push(&stack, &value),
          "stack clear", "push failed");
    b32_stack_clear(&stack);
    check(stack.count == 0UL,
          "stack clear", "clear did not reset count");
    b32_value_destroy(&value);
    b32_stack_destroy(&stack);
}

static void test_push_from_stack_during_growth(void)
{
    B32_VALUE_STACK stack;
    B32_VALUE value;
    const B32_VALUE *source;

    tests_run++;
    b32_stack_init(&stack, 32UL);
    b32_value_init(&value);
    b32_value_set_integer(&value, 77L);
    while (stack.count < 16UL) {
        check(b32_stack_push(&stack, &value),
              "stack self-copy growth", "initial push failed");
    }
    source = &stack.items[0];
    check(b32_stack_push(&stack, source),
          "stack self-copy growth", "push from stack during growth failed");
    check(stack.count == 17UL && stack.items[16].integer == 77L,
          "stack self-copy growth", "value changed during reallocation");
    b32_value_destroy(&value);
    b32_stack_destroy(&stack);
}

int main(void)
{
    test_integer_values();
    test_string_values_are_independent();
    test_stack_push_pop_and_peek();
    test_stack_underflow_and_limit();
    test_stack_clear_releases_items();
    test_push_from_stack_during_growth();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu VM stack test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu VM stack test groups completed.\n", tests_run);
    return 0;
}
