#ifndef BASIC32_MEMORY_H
#define BASIC32_MEMORY_H

/* BASIC-32 memory service. Platform-independent C89 implementation. */

void *b32_memory_alloc(unsigned long size);
void b32_memory_free(void *ptr);

#endif
