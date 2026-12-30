#ifndef BASIC32_BYTECODE_IO_H
#define BASIC32_BYTECODE_IO_H

#include "codegen.h"
#include "fs.h"

typedef enum {
    B32_BCIO_ERROR_NONE = 0,
    B32_BCIO_ERROR_ARGUMENT,
    B32_BCIO_ERROR_FILESYSTEM,
    B32_BCIO_ERROR_OUT_OF_MEMORY,
    B32_BCIO_ERROR_LIMIT,
    B32_BCIO_ERROR_FORMAT,
    B32_BCIO_ERROR_VERSION,
    B32_BCIO_ERROR_CHECKSUM,
    B32_BCIO_ERROR_INVALID_BYTECODE
} B32_BYTECODE_IO_ERROR;

/*
 * Portable BASIC-32 bytecode container.
 * All multi-byte fields are encoded explicitly as little-endian bytes.
 * No C structure is written directly to disk.
 */
int b32_bytecode_save(B32_FILESYSTEM *filesystem, const char *path,
                      const B32_BYTECODE *bytecode,
                      B32_BYTECODE_IO_ERROR *error);
int b32_bytecode_load(B32_FILESYSTEM *filesystem, const char *path,
                      B32_BYTECODE *bytecode,
                      B32_BYTECODE_IO_ERROR *error);
void b32_bytecode_destroy(B32_BYTECODE *bytecode);
const char *b32_bytecode_io_error_string(B32_BYTECODE_IO_ERROR error);

#endif
