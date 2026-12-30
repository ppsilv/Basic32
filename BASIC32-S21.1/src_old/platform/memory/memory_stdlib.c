#include "memory.h"

#include <stddef.h>
#include <stdlib.h>

void *b32_memory_alloc(unsigned long size)
{
    size_t native_size;

    if (size == 0UL) {
        size = 1UL;
    }

    native_size = (size_t)size;
    if ((unsigned long)native_size != size) {
        return (void *)0;
    }

    return malloc(native_size);
}

void b32_memory_free(void *ptr)
{
    free(ptr);
}
