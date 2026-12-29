#include "bytecode_io.h"

#include "memory.h"

#include <limits.h>
#include <string.h>

#define B32_BC_MAGIC_0 'B'
#define B32_BC_MAGIC_1 '3'
#define B32_BC_MAGIC_2 '2'
#define B32_BC_MAGIC_3 'C'
#define B32_BC_FORMAT_MAJOR 1U
#define B32_BC_FORMAT_MINOR 5U
#define B32_BC_HEADER_SIZE 36UL
#define B32_BC_MAX_FILE_SIZE (64UL * 1024UL * 1024UL)
#define B32_BC_MAX_INSTRUCTIONS 1000000UL
#define B32_BC_MAX_PROCEDURES 65535UL
#define B32_BC_MAX_DATA_ITEMS 1000000UL
#define B32_BC_MAX_PARAMETERS 4096UL
#define B32_BC_MAX_TEXT (16UL * 1024UL * 1024UL)
#define B32_BC_MAX_NAME 31UL
#define B32_U32_MAX 0xFFFFFFFFUL
#define B32_I32_MAX 2147483647L
#define B32_I32_MIN (-2147483647L - 1L)

typedef struct {
    unsigned char *data;
    unsigned long length;
    unsigned long capacity;
    int failed;
} B32_WRITER;

typedef struct {
    const unsigned char *data;
    unsigned long length;
    unsigned long offset;
    int failed;
    int out_of_memory;
} B32_READER;

static void set_error(B32_BYTECODE_IO_ERROR *error,
                      B32_BYTECODE_IO_ERROR value)
{
    if (error != (B32_BYTECODE_IO_ERROR *)0) {
        *error = value;
    }
}

static int writer_reserve(B32_WRITER *writer, unsigned long additional)
{
    unsigned long needed;
    unsigned long capacity;
    unsigned char *replacement;

    if (writer->failed) {
        return 0;
    }
    if (additional > B32_BC_MAX_FILE_SIZE - writer->length) {
        writer->failed = 1;
        return 0;
    }
    needed = writer->length + additional;
    if (needed <= writer->capacity) {
        return 1;
    }
    capacity = (writer->capacity == 0UL) ? 1024UL : writer->capacity;
    while (capacity < needed) {
        if (capacity > B32_BC_MAX_FILE_SIZE / 2UL) {
            capacity = B32_BC_MAX_FILE_SIZE;
            break;
        }
        capacity *= 2UL;
    }
    if (capacity < needed) {
        writer->failed = 1;
        return 0;
    }
    replacement = (unsigned char *)b32_memory_alloc(capacity);
    if (replacement == (unsigned char *)0) {
        writer->failed = 2;
        return 0;
    }
    if (writer->length > 0UL) {
        memcpy(replacement, writer->data, (size_t)writer->length);
    }
    b32_memory_free(writer->data);
    writer->data = replacement;
    writer->capacity = capacity;
    return 1;
}

static void writer_bytes(B32_WRITER *writer, const void *bytes,
                         unsigned long length)
{
    if (length == 0UL) {
        return;
    }
    if (bytes == (const void *)0) {
        writer->failed = 1;
        return;
    }
    if (!writer_reserve(writer, length)) {
        return;
    }
    memcpy(writer->data + writer->length, bytes, (size_t)length);
    writer->length += length;
}

static void writer_u8(B32_WRITER *writer, unsigned long value)
{
    unsigned char byte;

    if (value > 0xFFUL) {
        writer->failed = 1;
        return;
    }
    byte = (unsigned char)value;
    writer_bytes(writer, &byte, 1UL);
}

static void writer_u16(B32_WRITER *writer, unsigned long value)
{
    unsigned char bytes[2];

    if (value > 0xFFFFUL) {
        writer->failed = 1;
        return;
    }
    bytes[0] = (unsigned char)(value & 0xFFUL);
    bytes[1] = (unsigned char)((value >> 8) & 0xFFUL);
    writer_bytes(writer, bytes, 2UL);
}

static void writer_u32(B32_WRITER *writer, unsigned long value)
{
    unsigned char bytes[4];

    if (value > B32_U32_MAX) {
        writer->failed = 1;
        return;
    }
    bytes[0] = (unsigned char)(value & 0xFFUL);
    bytes[1] = (unsigned char)((value >> 8) & 0xFFUL);
    bytes[2] = (unsigned char)((value >> 16) & 0xFFUL);
    bytes[3] = (unsigned char)((value >> 24) & 0xFFUL);
    writer_bytes(writer, bytes, 4UL);
}

static unsigned long crc32_bytes(const unsigned char *data,
                                 unsigned long length)
{
    unsigned long crc;
    unsigned long i;
    unsigned long bit;

    crc = 0xFFFFFFFFUL;
    for (i = 0UL; i < length; i++) {
        crc ^= (unsigned long)data[i];
        for (bit = 0UL; bit < 8UL; bit++) {
            if ((crc & 1UL) != 0UL) {
                crc = (crc >> 1) ^ 0xEDB88320UL;
            } else {
                crc >>= 1;
            }
        }
        crc &= B32_U32_MAX;
    }
    return (crc ^ 0xFFFFFFFFUL) & B32_U32_MAX;
}

static unsigned long signed_to_u32(long value)
{
    return ((unsigned long)value) & B32_U32_MAX;
}

static long u32_to_signed(unsigned long value)
{
    unsigned long magnitude;

    value &= B32_U32_MAX;
    if ((value & 0x80000000UL) == 0UL) {
        return (long)value;
    }
    magnitude = ((~value) & B32_U32_MAX) + 1UL;
    if (magnitude == 0x80000000UL) {
        return B32_I32_MIN;
    }
    return -(long)magnitude;
}

static int ascii_name_equal(const char *left, unsigned long left_length,
                            const char *right, unsigned long right_length)
{
    unsigned long i;
    unsigned char a;
    unsigned char b;

    if (left_length != right_length) {
        return 0;
    }
    for (i = 0UL; i < left_length; i++) {
        a = (unsigned char)left[i];
        b = (unsigned char)right[i];
        if (a >= (unsigned char)'a' && a <= (unsigned char)'z') {
            a = (unsigned char)(a - (unsigned char)'a' + (unsigned char)'A');
        }
        if (b >= (unsigned char)'a' && b <= (unsigned char)'z') {
            b = (unsigned char)(b - (unsigned char)'a' + (unsigned char)'A');
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

static int valid_value_type(B32_VALUE_TYPE type)
{
    return type == B32_TYPE_INTEGER || type == B32_TYPE_STRING ||
           type == B32_TYPE_DOUBLE || type == B32_TYPE_DYNAMIC ||
           type == B32_TYPE_ARRAY_REFERENCE;
}

static int validate_bytecode(const B32_BYTECODE *bytecode)
{
    unsigned long i;
    unsigned long j;
    unsigned long k;
    const B32_INSTRUCTION *instruction;
    const B32_PROCEDURE_INFO *procedure;
    const B32_PARAMETER_INFO *parameter;
    const B32_DATA_ITEM *data_item;

    if (bytecode == (const B32_BYTECODE *)0 ||
        bytecode->instructions == (B32_INSTRUCTION *)0 ||
        bytecode->instruction_count == 0UL ||
        bytecode->instruction_count > B32_BC_MAX_INSTRUCTIONS ||
        bytecode->procedure_count > B32_BC_MAX_PROCEDURES ||
        (bytecode->procedure_count > 0UL &&
         bytecode->procedures == (B32_PROCEDURE_INFO *)0) ||
        bytecode->data_count > B32_BC_MAX_DATA_ITEMS ||
        (bytecode->data_count > 0UL &&
         bytecode->data_items == (B32_DATA_ITEM *)0) ||
        bytecode->main_temporary_count > B32_U32_MAX) {
        return 0;
    }

    for (i = 0UL; i < bytecode->instruction_count; i++) {
        instruction = &bytecode->instructions[i];
        if ((unsigned long)instruction->opcode >
                (unsigned long)BC_PUSH_F64 ||
            instruction->integer < B32_I32_MIN ||
            instruction->integer > B32_I32_MAX ||
            instruction->operand > B32_U32_MAX ||
            instruction->auxiliary > B32_U32_MAX ||
            instruction->text_length > B32_BC_MAX_TEXT ||
            (instruction->text_length > 0UL &&
             (instruction->text == (char *)0 ||
              memchr(instruction->text, '\0',
                     (size_t)instruction->text_length) != (void *)0)) ||
            instruction->line > B32_U32_MAX ||
            instruction->column > B32_U32_MAX ||
            instruction->statement_id > B32_U32_MAX) {
            return 0;
        }
        if (instruction->opcode == BC_JUMP ||
            instruction->opcode == BC_JUMP_IF_FALSE ||
            instruction->opcode == BC_JUMP_IF_TRUE ||
            instruction->opcode == BC_GOSUB ||
            instruction->opcode == BC_RESUME_TO) {
            if (instruction->operand >= bytecode->instruction_count) {
                return 0;
            }
        }
        if (instruction->opcode == BC_SET_ERROR_HANDLER &&
            (instruction->auxiliary > 1UL ||
             ((instruction->auxiliary & 1UL) == 0UL &&
              instruction->operand >= bytecode->instruction_count))) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_SUB ||
            instruction->opcode == BC_CALL_FUNCTION) {
            if (instruction->operand >= bytecode->procedure_count) {
                return 0;
            }
            procedure = &bytecode->procedures[instruction->operand];
            if ((instruction->opcode == BC_CALL_FUNCTION) !=
                (procedure->is_function != 0) ||
                instruction->auxiliary != procedure->parameter_count) {
                return 0;
            }
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            (instruction->operand < (unsigned long)B32_INTR_LEN ||
             instruction->operand > (unsigned long)B32_INTR_BINVAL)) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            ((instruction->operand == (unsigned long)B32_INTR_DATE ||
              instruction->operand == (unsigned long)B32_INTR_TIME ||
              instruction->operand == (unsigned long)B32_INTR_TIMER ||
              instruction->operand == (unsigned long)B32_INTR_INKEY) &&
             instruction->auxiliary != 0UL)) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            instruction->operand >= (unsigned long)B32_INTR_UCASE &&
            instruction->operand <= (unsigned long)B32_INTR_REVERSE &&
            instruction->auxiliary != 1UL) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            (instruction->operand == (unsigned long)B32_INTR_GCD ||
             instruction->operand == (unsigned long)B32_INTR_LCM) &&
            instruction->auxiliary != 2UL) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            instruction->operand == (unsigned long)B32_INTR_CLAMP &&
            instruction->auxiliary != 3UL) {
            return 0;
        }
        if (instruction->opcode == BC_CALL_INTRINSIC &&
            instruction->operand >= (unsigned long)B32_INTR_ISODD &&
            instruction->operand <= (unsigned long)B32_INTR_BINVAL &&
            instruction->auxiliary != 1UL) {
            return 0;
        }
        if (instruction->opcode == BC_DECLARE_ARRAY &&
            (instruction->integer != 0L && instruction->integer != 1L)) {
            return 0;
        }
        if (instruction->opcode == BC_RANDOMIZE &&
            (instruction->operand > 1UL || instruction->auxiliary != 0UL ||
             instruction->integer != 0L || instruction->text_length != 0UL)) {
            return 0;
        }
        if (instruction->opcode == BC_PUSH_F64 &&
            (instruction->integer != 0L || instruction->operand != 0UL ||
             instruction->auxiliary != 0UL || instruction->text == (char *)0 ||
             instruction->text_length == 0UL)) {
            return 0;
        }
        if (instruction->opcode == BC_READ_DATA &&
            instruction->operand != (unsigned long)B32_TYPE_INTEGER &&
            instruction->operand != (unsigned long)B32_TYPE_DOUBLE &&
            instruction->operand != (unsigned long)B32_TYPE_STRING) {
            return 0;
        }
        if (instruction->opcode == BC_RESTORE_DATA &&
            instruction->operand > bytecode->data_count) {
            return 0;
        }
    }

    for (i = 0UL; i < bytecode->data_count; i++) {
        data_item = &bytecode->data_items[i];
        if (data_item->type == B32_TYPE_INTEGER) {
            if (data_item->integer < B32_I32_MIN ||
                data_item->integer > B32_I32_MAX ||
                data_item->text != (char *)0 ||
                data_item->text_length != 0UL) {
                return 0;
            }
        } else if (data_item->type == B32_TYPE_DOUBLE ||
                   data_item->type == B32_TYPE_STRING) {
            if (data_item->integer != 0L ||
                data_item->text_length > B32_BC_MAX_TEXT ||
                (data_item->text_length > 0UL &&
                 (data_item->text == (char *)0 ||
                  memchr(data_item->text, '\0',
                         (size_t)data_item->text_length) != (void *)0)) ||
                (data_item->type == B32_TYPE_DOUBLE &&
                 data_item->text_length == 0UL)) {
                return 0;
            }
        } else {
            return 0;
        }
    }

    for (i = 0UL; i < bytecode->procedure_count; i++) {
        procedure = &bytecode->procedures[i];
        if (procedure->name == (char *)0 ||
            procedure->name_length == 0UL ||
            procedure->name_length > B32_BC_MAX_NAME ||
            memchr(procedure->name, '\0',
                   (size_t)procedure->name_length) != (void *)0 ||
            procedure->entry >= bytecode->instruction_count ||
            procedure->parameter_count > B32_BC_MAX_PARAMETERS ||
            procedure->temporary_count > B32_U32_MAX ||
            (procedure->parameter_count > 0UL &&
             procedure->parameters == (B32_PARAMETER_INFO *)0) ||
            (procedure->is_function != 0 && procedure->is_function != 1) ||
            !valid_value_type(procedure->return_type)) {
            return 0;
        }
        if (!procedure->is_function &&
            procedure->return_type != B32_TYPE_DYNAMIC) {
            return 0;
        }
        if (procedure->is_function &&
            procedure->return_type != B32_TYPE_INTEGER &&
            procedure->return_type != B32_TYPE_DOUBLE &&
            procedure->return_type != B32_TYPE_STRING) {
            return 0;
        }
        for (k = 0UL; k < procedure->parameter_count; k++) {
            parameter = &procedure->parameters[k];
            if (parameter->name == (char *)0 ||
                parameter->name_length == 0UL ||
                parameter->name_length > B32_BC_MAX_NAME ||
                memchr(parameter->name, '\0',
                       (size_t)parameter->name_length) != (void *)0 ||
                !valid_value_type(parameter->type) ||
                (parameter->is_array != 0 && parameter->is_array != 1)) {
                return 0;
            }
        }
    }
    for (i = 0UL; i < bytecode->procedure_count; i++) {
        procedure = &bytecode->procedures[i];
        for (j = i + 1UL; j < bytecode->procedure_count; j++) {
            if (ascii_name_equal(procedure->name, procedure->name_length,
                    bytecode->procedures[j].name,
                    bytecode->procedures[j].name_length)) {
                return 0;
            }
        }
    }
    return 1;
}

static void serialize_payload(B32_WRITER *writer,
                              const B32_BYTECODE *bytecode)
{
    unsigned long i;
    unsigned long j;
    const B32_INSTRUCTION *instruction;
    const B32_PROCEDURE_INFO *procedure;
    const B32_PARAMETER_INFO *parameter;

    for (i = 0UL; i < bytecode->instruction_count; i++) {
        instruction = &bytecode->instructions[i];
        writer_u16(writer, (unsigned long)instruction->opcode);
        writer_u16(writer, 0UL);
        writer_u32(writer, signed_to_u32(instruction->integer));
        writer_u32(writer, instruction->operand);
        writer_u32(writer, instruction->auxiliary);
        writer_u32(writer, instruction->text_length);
        writer_u32(writer, instruction->line);
        writer_u32(writer, instruction->column);
        writer_u32(writer, instruction->statement_id);
        writer_bytes(writer, instruction->text, instruction->text_length);
    }

    for (i = 0UL; i < bytecode->procedure_count; i++) {
        procedure = &bytecode->procedures[i];
        writer_u32(writer, procedure->name_length);
        writer_bytes(writer, procedure->name, procedure->name_length);
        writer_u32(writer, procedure->entry);
        writer_u32(writer, procedure->parameter_count);
        writer_u32(writer, procedure->temporary_count);
        writer_u8(writer, (unsigned long)procedure->is_function);
        writer_u8(writer, (unsigned long)procedure->return_type);
        writer_u16(writer, 0UL);
        for (j = 0UL; j < procedure->parameter_count; j++) {
            parameter = &procedure->parameters[j];
            writer_u32(writer, parameter->name_length);
            writer_bytes(writer, parameter->name, parameter->name_length);
            writer_u8(writer, (unsigned long)parameter->type);
            writer_u8(writer, (unsigned long)parameter->is_array);
            writer_u16(writer, 0UL);
        }
    }

    writer_u32(writer, bytecode->data_count);
    for (i = 0UL; i < bytecode->data_count; i++) {
        writer_u8(writer, (unsigned long)bytecode->data_items[i].type);
        writer_u8(writer, 0UL);
        writer_u16(writer, 0UL);
        writer_u32(writer,
            signed_to_u32(bytecode->data_items[i].integer));
        writer_u32(writer, bytecode->data_items[i].text_length);
        writer_bytes(writer, bytecode->data_items[i].text,
                     bytecode->data_items[i].text_length);
    }
}

static void make_header(unsigned char header[B32_BC_HEADER_SIZE],
                        const B32_BYTECODE *bytecode,
                        unsigned long payload_size,
                        unsigned long checksum)
{
    B32_WRITER writer;

    writer.data = header;
    writer.length = 0UL;
    writer.capacity = B32_BC_HEADER_SIZE;
    writer.failed = 0;
    writer_bytes(&writer, "B32C", 4UL);
    writer_u16(&writer, B32_BC_FORMAT_MAJOR);
    writer_u16(&writer, B32_BC_FORMAT_MINOR);
    writer_u32(&writer, B32_BC_HEADER_SIZE);
    writer_u32(&writer, 0UL);
    writer_u32(&writer, bytecode->instruction_count);
    writer_u32(&writer, bytecode->procedure_count);
    writer_u32(&writer, bytecode->main_temporary_count);
    writer_u32(&writer, payload_size);
    writer_u32(&writer, checksum);
}

static int write_all(B32_FILESYSTEM *filesystem, void *handle,
                     const unsigned char *data, unsigned long length)
{
    unsigned long offset;
    unsigned long chunk;

    offset = 0UL;
    while (offset < length) {
        chunk = length - offset;
        if (chunk > 4096UL) {
            chunk = 4096UL;
        }
        if (!b32_fs_write(filesystem, handle, data + offset, chunk)) {
            return 0;
        }
        offset += chunk;
    }
    return 1;
}

int b32_bytecode_save(B32_FILESYSTEM *filesystem, const char *path,
                      const B32_BYTECODE *bytecode,
                      B32_BYTECODE_IO_ERROR *error)
{
    B32_WRITER payload;
    unsigned char header[B32_BC_HEADER_SIZE];
    void *handle;
    int success;
    int close_success;

    set_error(error, B32_BCIO_ERROR_NONE);
    if (filesystem == (B32_FILESYSTEM *)0 || path == (const char *)0 ||
        bytecode == (const B32_BYTECODE *)0) {
        set_error(error, B32_BCIO_ERROR_ARGUMENT);
        return 0;
    }
    if (!validate_bytecode(bytecode)) {
        set_error(error, B32_BCIO_ERROR_INVALID_BYTECODE);
        return 0;
    }

    payload.data = (unsigned char *)0;
    payload.length = 0UL;
    payload.capacity = 0UL;
    payload.failed = 0;
    serialize_payload(&payload, bytecode);
    if (payload.failed || payload.length > B32_BC_MAX_FILE_SIZE -
                                      B32_BC_HEADER_SIZE) {
        b32_memory_free(payload.data);
        set_error(error, payload.failed == 2 ?
                         B32_BCIO_ERROR_OUT_OF_MEMORY :
                         B32_BCIO_ERROR_LIMIT);
        return 0;
    }
    make_header(header, bytecode, payload.length,
                crc32_bytes(payload.data, payload.length));

    handle = (void *)0;
    if (!b32_fs_open(filesystem, path, B32_FS_MODE_BINARY_OUTPUT, &handle)) {
        b32_memory_free(payload.data);
        set_error(error, B32_BCIO_ERROR_FILESYSTEM);
        return 0;
    }
    success = write_all(filesystem, handle, header, B32_BC_HEADER_SIZE) &&
              write_all(filesystem, handle, payload.data, payload.length);
    close_success = b32_fs_close(filesystem, handle);
    b32_memory_free(payload.data);
    if (!success || !close_success) {
        set_error(error, B32_BCIO_ERROR_FILESYSTEM);
        return 0;
    }
    return 1;
}

static int read_exact(B32_FILESYSTEM *filesystem, void *handle,
                      unsigned char *data, unsigned long length)
{
    unsigned long offset;
    long count;

    offset = 0UL;
    while (offset < length) {
        count = b32_fs_read(filesystem, handle, data + offset,
                            length - offset);
        if (count <= 0L) {
            return 0;
        }
        offset += (unsigned long)count;
    }
    return 1;
}

static unsigned long reader_u8(B32_READER *reader)
{
    unsigned long value;

    if (reader->failed || reader->offset >= reader->length) {
        reader->failed = 1;
        return 0UL;
    }
    value = (unsigned long)reader->data[reader->offset++];
    return value;
}

static unsigned long reader_u16(B32_READER *reader)
{
    unsigned long a;
    unsigned long b;

    a = reader_u8(reader);
    b = reader_u8(reader);
    return a | (b << 8);
}

static unsigned long reader_u32(B32_READER *reader)
{
    unsigned long a;
    unsigned long b;
    unsigned long c;
    unsigned long d;

    a = reader_u8(reader);
    b = reader_u8(reader);
    c = reader_u8(reader);
    d = reader_u8(reader);
    return a | (b << 8) | (c << 16) | (d << 24);
}

static void reader_bytes(B32_READER *reader, void *destination,
                         unsigned long length)
{
    if (reader->failed || length > reader->length - reader->offset ||
        (destination == (void *)0 && length > 0UL)) {
        reader->failed = 1;
        return;
    }
    if (length > 0UL) {
        memcpy(destination, reader->data + reader->offset, (size_t)length);
    }
    reader->offset += length;
}

static char *reader_text(B32_READER *reader, unsigned long length,
                         unsigned long maximum)
{
    char *text;

    if (length > maximum || length > reader->length - reader->offset ||
        length == B32_U32_MAX) {
        reader->failed = 1;
        return (char *)0;
    }
    text = (char *)b32_memory_alloc(length + 1UL);
    if (text == (char *)0) {
        reader->failed = 1;
        reader->out_of_memory = 1;
        return (char *)0;
    }
    reader_bytes(reader, text, length);
    text[length] = '\0';
    if (reader->failed) {
        b32_memory_free(text);
        return (char *)0;
    }
    return text;
}

void b32_bytecode_destroy(B32_BYTECODE *bytecode)
{
    unsigned long i;
    unsigned long j;

    if (bytecode == (B32_BYTECODE *)0) {
        return;
    }
    if (bytecode->instructions != (B32_INSTRUCTION *)0) {
        for (i = 0UL; i < bytecode->instruction_count; i++) {
            b32_memory_free(bytecode->instructions[i].text);
        }
    }
    b32_memory_free(bytecode->instructions);
    if (bytecode->procedures != (B32_PROCEDURE_INFO *)0) {
        for (i = 0UL; i < bytecode->procedure_count; i++) {
            b32_memory_free(bytecode->procedures[i].name);
            if (bytecode->procedures[i].parameters !=
                (B32_PARAMETER_INFO *)0) {
                for (j = 0UL; j < bytecode->procedures[i].parameter_count; j++) {
                    b32_memory_free(bytecode->procedures[i].parameters[j].name);
                }
            }
            b32_memory_free(bytecode->procedures[i].parameters);
        }
    }
    b32_memory_free(bytecode->procedures);
    if (bytecode->data_items != (B32_DATA_ITEM *)0) {
        for (i = 0UL; i < bytecode->data_count; i++) {
            b32_memory_free(bytecode->data_items[i].text);
        }
    }
    b32_memory_free(bytecode->data_items);
    memset(bytecode, 0, sizeof(*bytecode));
}

static int allocate_bytecode(B32_BYTECODE *bytecode,
                             unsigned long instruction_count,
                             unsigned long procedure_count)
{
    if (instruction_count == 0UL ||
        instruction_count > B32_BC_MAX_INSTRUCTIONS ||
        procedure_count > B32_BC_MAX_PROCEDURES) {
        return 0;
    }
    bytecode->instructions = (B32_INSTRUCTION *)b32_memory_alloc(
        instruction_count * (unsigned long)sizeof(B32_INSTRUCTION));
    if (bytecode->instructions == (B32_INSTRUCTION *)0) {
        return 0;
    }
    memset(bytecode->instructions, 0,
           (size_t)(instruction_count * sizeof(B32_INSTRUCTION)));
    bytecode->instruction_count = instruction_count;
    bytecode->instruction_capacity = instruction_count;
    if (procedure_count > 0UL) {
        bytecode->procedures = (B32_PROCEDURE_INFO *)b32_memory_alloc(
            procedure_count * (unsigned long)sizeof(B32_PROCEDURE_INFO));
        if (bytecode->procedures == (B32_PROCEDURE_INFO *)0) {
            return 0;
        }
        memset(bytecode->procedures, 0,
               (size_t)(procedure_count * sizeof(B32_PROCEDURE_INFO)));
        bytecode->procedure_count = procedure_count;
        bytecode->procedure_capacity = procedure_count;
    }
    return 1;
}

static int deserialize_payload(B32_READER *reader, B32_BYTECODE *bytecode,
                               unsigned long format_minor)
{
    unsigned long i;
    unsigned long j;
    unsigned long opcode;
    unsigned long reserved;
    unsigned long value;
    B32_INSTRUCTION *instruction;
    B32_PROCEDURE_INFO *procedure;
    B32_PARAMETER_INFO *parameter;
    B32_DATA_ITEM *data_item;
    unsigned long data_count;

    for (i = 0UL; i < bytecode->instruction_count; i++) {
        instruction = &bytecode->instructions[i];
        opcode = reader_u16(reader);
        reserved = reader_u16(reader);
        if (reserved != 0UL || opcode >
            (format_minor == 0UL ? (unsigned long)BC_CALL_INTRINSIC :
             (format_minor == 1UL ? (unsigned long)BC_RESTORE_DATA :
              (format_minor < 5UL ? (unsigned long)BC_RANDOMIZE :
                                   (unsigned long)BC_PUSH_F64)))) {
            reader->failed = 1;
            return 0;
        }
        instruction->opcode = (B32_OPCODE)opcode;
        value = reader_u32(reader);
        instruction->integer = u32_to_signed(value);
        instruction->operand = reader_u32(reader);
        if (instruction->opcode == BC_DECLARE_ARRAY &&
            (instruction->integer < 0L || instruction->integer > 1L ||
             (format_minor < 3UL && instruction->integer != 0L))) {
            reader->failed = 1;
            return 0;
        }
        instruction->auxiliary = reader_u32(reader);
        instruction->text_length = reader_u32(reader);
        instruction->line = reader_u32(reader);
        instruction->column = reader_u32(reader);
        instruction->statement_id = reader_u32(reader);
        if (instruction->text_length > B32_BC_MAX_TEXT ||
            (instruction->opcode == BC_CALL_INTRINSIC &&
             instruction->operand >
                (format_minor < 2UL ? (unsigned long)B32_INTR_RND :
                 (format_minor < 3UL ? (unsigned long)B32_INTR_TIMER :
                  (format_minor < 4UL ? (unsigned long)B32_INTR_REVERSE :
                                       (unsigned long)B32_INTR_BINVAL))))) {
            reader->failed = 1;
            return 0;
        }
        if (instruction->text_length > 0UL) {
            instruction->text = reader_text(reader,
                instruction->text_length, B32_BC_MAX_TEXT);
            if (instruction->text == (char *)0) {
                return 0;
            }
        }
    }

    for (i = 0UL; i < bytecode->procedure_count; i++) {
        procedure = &bytecode->procedures[i];
        value = reader_u32(reader);
        procedure->name_length = value;
        procedure->name = reader_text(reader, value, B32_BC_MAX_NAME);
        procedure->entry = reader_u32(reader);
        procedure->parameter_count = reader_u32(reader);
        procedure->temporary_count = reader_u32(reader);
        procedure->is_function = (int)reader_u8(reader);
        procedure->return_type = (B32_VALUE_TYPE)reader_u8(reader);
        reserved = reader_u16(reader);
        if (format_minor < 5UL &&
            procedure->return_type == B32_TYPE_DOUBLE) {
            reader->failed = 1;
            return 0;
        }
        if (reader->failed || reserved != 0UL ||
            procedure->parameter_count > B32_BC_MAX_PARAMETERS ||
            procedure->parameter_count >
                (reader->length - reader->offset) / 9UL) {
            reader->failed = 1;
            return 0;
        }
        if (procedure->parameter_count > 0UL) {
            procedure->parameters = (B32_PARAMETER_INFO *)b32_memory_alloc(
                procedure->parameter_count *
                (unsigned long)sizeof(B32_PARAMETER_INFO));
            if (procedure->parameters == (B32_PARAMETER_INFO *)0) {
                reader->failed = 1;
                reader->out_of_memory = 1;
                return 0;
            }
            memset(procedure->parameters, 0,
                (size_t)(procedure->parameter_count *
                         sizeof(B32_PARAMETER_INFO)));
        }
        for (j = 0UL; j < procedure->parameter_count; j++) {
            parameter = &procedure->parameters[j];
            value = reader_u32(reader);
            parameter->name_length = value;
            parameter->name = reader_text(reader, value, B32_BC_MAX_NAME);
            parameter->type = (B32_VALUE_TYPE)reader_u8(reader);
            parameter->is_array = (int)reader_u8(reader);
            reserved = reader_u16(reader);
            if (format_minor < 5UL && parameter->type == B32_TYPE_DOUBLE) {
                reader->failed = 1;
                return 0;
            }
            if (reader->failed || reserved != 0UL) {
                reader->failed = 1;
                return 0;
            }
        }
    }
    if (format_minor >= 1UL) {
        data_count = reader_u32(reader);
        if (reader->failed || data_count > B32_BC_MAX_DATA_ITEMS ||
            data_count > (reader->length - reader->offset) / 12UL) {
            reader->failed = 1;
            return 0;
        }
        if (data_count > 0UL) {
            bytecode->data_items = (B32_DATA_ITEM *)b32_memory_alloc(
                data_count * (unsigned long)sizeof(B32_DATA_ITEM));
            if (bytecode->data_items == (B32_DATA_ITEM *)0) {
                reader->failed = 1;
                reader->out_of_memory = 1;
                return 0;
            }
            memset(bytecode->data_items, 0,
                   (size_t)(data_count * sizeof(B32_DATA_ITEM)));
            bytecode->data_count = data_count;
            bytecode->data_capacity = data_count;
        }
        for (i = 0UL; i < data_count; i++) {
            data_item = &bytecode->data_items[i];
            data_item->type = (B32_VALUE_TYPE)reader_u8(reader);
            reserved = reader_u8(reader);
            value = reader_u16(reader);
            data_item->integer = u32_to_signed(reader_u32(reader));
            if (format_minor < 5UL &&
                data_item->type == B32_TYPE_DOUBLE) {
                reader->failed = 1;
                return 0;
            }
            data_item->text_length = reader_u32(reader);
            if (reader->failed || reserved != 0UL || value != 0UL ||
                data_item->text_length > B32_BC_MAX_TEXT ||
                data_item->text_length > reader->length - reader->offset) {
                reader->failed = 1;
                return 0;
            }
            if (data_item->text_length > 0UL) {
                data_item->text = reader_text(reader,
                    data_item->text_length, B32_BC_MAX_TEXT);
                if (data_item->text == (char *)0) {
                    return 0;
                }
            }
        }
    }
    if (reader->failed || reader->offset != reader->length) {
        reader->failed = 1;
        return 0;
    }
    return validate_bytecode(bytecode);
}

int b32_bytecode_load(B32_FILESYSTEM *filesystem, const char *path,
                      B32_BYTECODE *bytecode,
                      B32_BYTECODE_IO_ERROR *error)
{
    unsigned char header[B32_BC_HEADER_SIZE];
    unsigned char *payload;
    unsigned char extra;
    void *handle;
    long count;
    unsigned long major;
    unsigned long minor;
    unsigned long header_size;
    unsigned long flags;
    unsigned long instruction_count;
    unsigned long procedure_count;
    unsigned long main_temporaries;
    unsigned long payload_size;
    unsigned long checksum;
    unsigned long minimum_payload;
    int close_success;
    B32_READER reader;
    int result;

    set_error(error, B32_BCIO_ERROR_NONE);
    if (filesystem == (B32_FILESYSTEM *)0 || path == (const char *)0 ||
        bytecode == (B32_BYTECODE *)0) {
        set_error(error, B32_BCIO_ERROR_ARGUMENT);
        return 0;
    }
    memset(bytecode, 0, sizeof(*bytecode));
    handle = (void *)0;
    if (!b32_fs_open(filesystem, path, B32_FS_MODE_BINARY_INPUT, &handle)) {
        set_error(error, B32_BCIO_ERROR_FILESYSTEM);
        return 0;
    }
    payload = (unsigned char *)0;
    result = 0;
    if (!read_exact(filesystem, handle, header, B32_BC_HEADER_SIZE)) {
        set_error(error, B32_BCIO_ERROR_FORMAT);
        goto done;
    }
    if (memcmp(header, "B32C", 4U) != 0) {
        set_error(error, B32_BCIO_ERROR_FORMAT);
        goto done;
    }
    reader.data = header;
    reader.length = B32_BC_HEADER_SIZE;
    reader.offset = 4UL;
    reader.failed = 0;
    reader.out_of_memory = 0;
    major = reader_u16(&reader);
    minor = reader_u16(&reader);
    header_size = reader_u32(&reader);
    flags = reader_u32(&reader);
    instruction_count = reader_u32(&reader);
    procedure_count = reader_u32(&reader);
    main_temporaries = reader_u32(&reader);
    payload_size = reader_u32(&reader);
    checksum = reader_u32(&reader);
    if (major != B32_BC_FORMAT_MAJOR || minor > B32_BC_FORMAT_MINOR) {
        set_error(error, B32_BCIO_ERROR_VERSION);
        goto done;
    }
    if (reader.failed || header_size != B32_BC_HEADER_SIZE || flags != 0UL ||
        payload_size > B32_BC_MAX_FILE_SIZE - B32_BC_HEADER_SIZE ||
        instruction_count == 0UL ||
        instruction_count > B32_BC_MAX_INSTRUCTIONS ||
        procedure_count > B32_BC_MAX_PROCEDURES) {
        set_error(error, B32_BCIO_ERROR_LIMIT);
        goto done;
    }
    minimum_payload = instruction_count * 32UL;
    if (procedure_count > (B32_BC_MAX_FILE_SIZE / 21UL) ||
        minimum_payload > payload_size ||
        procedure_count * 21UL > payload_size - minimum_payload ||
        (minor >= 1UL && payload_size - minimum_payload -
         procedure_count * 21UL < 4UL)) {
        set_error(error, B32_BCIO_ERROR_FORMAT);
        goto done;
    }
    payload = (unsigned char *)b32_memory_alloc(payload_size == 0UL ?
                                                1UL : payload_size);
    if (payload == (unsigned char *)0) {
        set_error(error, B32_BCIO_ERROR_OUT_OF_MEMORY);
        goto done;
    }
    if (!read_exact(filesystem, handle, payload, payload_size)) {
        set_error(error, B32_BCIO_ERROR_FORMAT);
        goto done;
    }
    count = b32_fs_read(filesystem, handle, &extra, 1UL);
    if (count != 0L) {
        set_error(error, B32_BCIO_ERROR_FORMAT);
        goto done;
    }
    if (crc32_bytes(payload, payload_size) != checksum) {
        set_error(error, B32_BCIO_ERROR_CHECKSUM);
        goto done;
    }
    if (!allocate_bytecode(bytecode, instruction_count, procedure_count)) {
        set_error(error, B32_BCIO_ERROR_OUT_OF_MEMORY);
        goto done;
    }
    bytecode->main_temporary_count = main_temporaries;
    reader.data = payload;
    reader.length = payload_size;
    reader.offset = 0UL;
    reader.failed = 0;
    reader.out_of_memory = 0;
    if (!deserialize_payload(&reader, bytecode, minor)) {
        if (reader.out_of_memory) {
            set_error(error, B32_BCIO_ERROR_OUT_OF_MEMORY);
        } else {
            set_error(error, reader.failed ? B32_BCIO_ERROR_FORMAT :
                                             B32_BCIO_ERROR_INVALID_BYTECODE);
        }
        goto done;
    }
    result = 1;

done:
    close_success = b32_fs_close(filesystem, handle);
    b32_memory_free(payload);
    if (!close_success) {
        set_error(error, B32_BCIO_ERROR_FILESYSTEM);
        result = 0;
    }
    if (!result) {
        b32_bytecode_destroy(bytecode);
    }
    return result;
}

const char *b32_bytecode_io_error_string(B32_BYTECODE_IO_ERROR error)
{
    switch (error) {
        case B32_BCIO_ERROR_NONE: return "no bytecode I/O error";
        case B32_BCIO_ERROR_ARGUMENT: return "invalid bytecode I/O argument";
        case B32_BCIO_ERROR_FILESYSTEM: return "bytecode filesystem error";
        case B32_BCIO_ERROR_OUT_OF_MEMORY: return "out of memory";
        case B32_BCIO_ERROR_LIMIT: return "bytecode file exceeds a format limit";
        case B32_BCIO_ERROR_FORMAT: return "invalid or truncated bytecode file";
        case B32_BCIO_ERROR_VERSION: return "unsupported bytecode format version";
        case B32_BCIO_ERROR_CHECKSUM: return "bytecode checksum mismatch";
        case B32_BCIO_ERROR_INVALID_BYTECODE: return "invalid bytecode structure";
        default: return "unknown bytecode I/O error";
    }
}
