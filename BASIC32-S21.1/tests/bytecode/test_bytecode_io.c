#include "bytecode_io.h"
#include "memory.h"

#include <stdio.h>
#include <string.h>

#define TEST_PATH "build/bytecode_roundtrip.b32"
#define BAD_PATH "build/bytecode_bad.b32"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int bytecode_equal(const B32_BYTECODE *left,
                          const B32_BYTECODE *right)
{
    unsigned long i;
    unsigned long j;
    const B32_INSTRUCTION *a;
    const B32_INSTRUCTION *b;
    const B32_PROCEDURE_INFO *pa;
    const B32_PROCEDURE_INFO *pb;

    if (left->instruction_count != right->instruction_count ||
        left->procedure_count != right->procedure_count ||
        left->main_temporary_count != right->main_temporary_count ||
        left->data_count != right->data_count) {
        return 0;
    }
    for (i = 0UL; i < left->instruction_count; i++) {
        a = &left->instructions[i];
        b = &right->instructions[i];
        if (a->opcode != b->opcode || a->integer != b->integer ||
            a->operand != b->operand || a->auxiliary != b->auxiliary ||
            a->text_length != b->text_length || a->line != b->line ||
            a->column != b->column || a->statement_id != b->statement_id) {
            return 0;
        }
        if (a->text_length > 0UL &&
            (a->text == (char *)0 || b->text == (char *)0 ||
             memcmp(a->text, b->text, (size_t)a->text_length) != 0)) {
            return 0;
        }
    }
    for (i = 0UL; i < left->procedure_count; i++) {
        pa = &left->procedures[i];
        pb = &right->procedures[i];
        if (pa->name_length != pb->name_length ||
            memcmp(pa->name, pb->name, (size_t)pa->name_length) != 0 ||
            pa->entry != pb->entry ||
            pa->parameter_count != pb->parameter_count ||
            pa->temporary_count != pb->temporary_count ||
            pa->is_function != pb->is_function ||
            pa->return_type != pb->return_type) {
            return 0;
        }
        for (j = 0UL; j < pa->parameter_count; j++) {
            if (pa->parameters[j].name_length !=
                    pb->parameters[j].name_length ||
                memcmp(pa->parameters[j].name, pb->parameters[j].name,
                       (size_t)pa->parameters[j].name_length) != 0 ||
                pa->parameters[j].type != pb->parameters[j].type ||
                pa->parameters[j].is_array != pb->parameters[j].is_array) {
                return 0;
            }
        }
    }
    for (i = 0UL; i < left->data_count; i++) {
        if (left->data_items[i].type != right->data_items[i].type ||
            left->data_items[i].integer != right->data_items[i].integer ||
            left->data_items[i].text_length !=
                right->data_items[i].text_length) {
            return 0;
        }
        if (left->data_items[i].text_length > 0UL &&
            (left->data_items[i].text == (char *)0 ||
             right->data_items[i].text == (char *)0 ||
             memcmp(left->data_items[i].text, right->data_items[i].text,
                    (size_t)left->data_items[i].text_length) != 0)) {
            return 0;
        }
    }
    return 1;
}

static void init_sample(B32_BYTECODE *bytecode)
{
    const char *literal;

    memset(bytecode, 0, sizeof(*bytecode));
    literal = "B32 serialized";
    bytecode->instructions = (B32_INSTRUCTION *)b32_memory_alloc(
        3UL * (unsigned long)sizeof(B32_INSTRUCTION));
    bytecode->procedures = (B32_PROCEDURE_INFO *)b32_memory_alloc(
        (unsigned long)sizeof(B32_PROCEDURE_INFO));
    bytecode->data_items = (B32_DATA_ITEM *)b32_memory_alloc(
        2UL * (unsigned long)sizeof(B32_DATA_ITEM));
    if (bytecode->instructions == (B32_INSTRUCTION *)0 ||
        bytecode->procedures == (B32_PROCEDURE_INFO *)0 ||
        bytecode->data_items == (B32_DATA_ITEM *)0) {
        return;
    }
    memset(bytecode->instructions, 0,
           3U * sizeof(B32_INSTRUCTION));
    memset(bytecode->procedures, 0, sizeof(B32_PROCEDURE_INFO));
    memset(bytecode->data_items, 0, 2U * sizeof(B32_DATA_ITEM));
    bytecode->instruction_count = 3UL;
    bytecode->instruction_capacity = 3UL;
    bytecode->procedure_count = 1UL;
    bytecode->procedure_capacity = 1UL;
    bytecode->main_temporary_count = 7UL;
    bytecode->data_count = 2UL;
    bytecode->data_capacity = 2UL;
    bytecode->data_items[0].type = B32_TYPE_INTEGER;
    bytecode->data_items[0].integer = -123;
    bytecode->data_items[1].type = B32_TYPE_STRING;
    bytecode->data_items[1].text = (char *)b32_memory_alloc(5UL);
    if (bytecode->data_items[1].text != (char *)0) {
        memcpy(bytecode->data_items[1].text, "DATA", 5U);
    }
    bytecode->data_items[1].text_length = 4UL;

    bytecode->instructions[0].opcode = BC_PUSH_I32;
    bytecode->instructions[0].integer = (-2147483647L - 1L);
    bytecode->instructions[0].line = 1UL;
    bytecode->instructions[0].column = 3UL;
    bytecode->instructions[0].statement_id = 1UL;

    bytecode->instructions[1].opcode = BC_PUSH_STRING;
    bytecode->instructions[1].text_length =
        (unsigned long)strlen(literal);
    bytecode->instructions[1].text = (char *)b32_memory_alloc(
        bytecode->instructions[1].text_length + 1UL);
    if (bytecode->instructions[1].text != (char *)0) {
        memcpy(bytecode->instructions[1].text, literal,
               (size_t)bytecode->instructions[1].text_length + 1U);
    }
    bytecode->instructions[1].line = 2UL;
    bytecode->instructions[1].column = 5UL;
    bytecode->instructions[1].statement_id = 2UL;

    bytecode->instructions[2].opcode = BC_HALT;
    bytecode->instructions[2].line = 3UL;
    bytecode->instructions[2].column = 1UL;
    bytecode->instructions[2].statement_id = 3UL;

    bytecode->procedures[0].name = (char *)b32_memory_alloc(6UL);
    bytecode->procedures[0].parameters = (B32_PARAMETER_INFO *)
        b32_memory_alloc((unsigned long)sizeof(B32_PARAMETER_INFO));
    if (bytecode->procedures[0].name != (char *)0) {
        memcpy(bytecode->procedures[0].name, "FTEST", 6U);
    }
    if (bytecode->procedures[0].parameters != (B32_PARAMETER_INFO *)0) {
        memset(bytecode->procedures[0].parameters, 0,
               sizeof(B32_PARAMETER_INFO));
        bytecode->procedures[0].parameters[0].name =
            (char *)b32_memory_alloc(2UL);
        if (bytecode->procedures[0].parameters[0].name != (char *)0) {
            memcpy(bytecode->procedures[0].parameters[0].name, "X", 2U);
        }
        bytecode->procedures[0].parameters[0].name_length = 1UL;
        bytecode->procedures[0].parameters[0].type = B32_TYPE_INTEGER;
        bytecode->procedures[0].parameters[0].is_array = 0;
    }
    bytecode->procedures[0].name_length = 5UL;
    bytecode->procedures[0].entry = 2UL;
    bytecode->procedures[0].parameter_count = 1UL;
    bytecode->procedures[0].temporary_count = 3UL;
    bytecode->procedures[0].is_function = 1;
    bytecode->procedures[0].return_type = B32_TYPE_INTEGER;
}

static int write_bytes(B32_FILESYSTEM *filesystem, const char *path,
                       const unsigned char *bytes, unsigned long length)
{
    void *handle;
    int ok;
    int close_ok;

    handle = (void *)0;
    if (!b32_fs_open(filesystem, path, B32_FS_MODE_BINARY_OUTPUT, &handle)) {
        return 0;
    }
    ok = b32_fs_write(filesystem, handle, bytes, length);
    close_ok = b32_fs_close(filesystem, handle);
    return ok && close_ok;
}

static void test_round_trip(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE source;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int saved;
    int opened;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    init_sample(&source);
    memset(&loaded, 0, sizeof(loaded));
    opened = source.instructions != (B32_INSTRUCTION *)0 &&
             source.procedures != (B32_PROCEDURE_INFO *)0 &&
             source.instructions[1].text != (char *)0 &&
             source.procedures[0].name != (char *)0 &&
             source.procedures[0].parameters != (B32_PARAMETER_INFO *)0 &&
             source.procedures[0].parameters[0].name != (char *)0;
    if (!opened) {
        fail_test("round trip", "could not allocate sample bytecode");
    } else {
        saved = b32_bytecode_save(&filesystem, TEST_PATH, &source, &error);
        if (!saved ||
            !b32_bytecode_load(&filesystem, TEST_PATH, &loaded, &error) ||
            !bytecode_equal(&source, &loaded)) {
            fail_test("round trip", b32_bytecode_io_error_string(error));
        }
    }
    b32_bytecode_destroy(&loaded);
    b32_bytecode_destroy(&source);
}

static void test_checksum_rejected(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE source;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    void *handle;
    unsigned char byte;
    int changed;
    int loaded_ok;
    int close_ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    init_sample(&source);
    memset(&loaded, 0, sizeof(loaded));
    if (source.instructions == (B32_INSTRUCTION *)0 ||
        source.procedures == (B32_PROCEDURE_INFO *)0 ||
        source.instructions[1].text == (char *)0 ||
        source.procedures[0].name == (char *)0 ||
        source.procedures[0].parameters == (B32_PARAMETER_INFO *)0 ||
        source.procedures[0].parameters[0].name == (char *)0 ||
        !b32_bytecode_save(&filesystem, TEST_PATH, &source, &error)) {
        fail_test("checksum", "could not prepare valid bytecode");
    } else {
        handle = (void *)0;
        changed = b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_BINARY,
                              &handle);
        if (changed) {
            changed = b32_fs_seek(&filesystem, handle, 36UL);
        }
        byte = 0x7FUL;
        if (changed) {
            changed = b32_fs_write(&filesystem, handle, &byte, 1UL);
        }
        close_ok = (handle != (void *)0) ?
                   b32_fs_close(&filesystem, handle) : 0;
        loaded_ok = b32_bytecode_load(&filesystem, TEST_PATH, &loaded,
                                      &error);
        if (!changed || !close_ok || loaded_ok ||
            error != B32_BCIO_ERROR_CHECKSUM) {
            fail_test("checksum", "modified payload was not rejected by CRC32");
        }
    }
    b32_bytecode_destroy(&loaded);
    b32_bytecode_destroy(&source);
}

static void test_truncated_file(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    const unsigned char short_data[4] = { 'B', '3', '2', 'C' };
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = write_bytes(&filesystem, BAD_PATH, short_data, 4UL);
    if (!ok || b32_bytecode_load(&filesystem, BAD_PATH, &loaded, &error) ||
        error != B32_BCIO_ERROR_FORMAT) {
        fail_test("truncated file", "short bytecode file was not rejected");
    }
    b32_bytecode_destroy(&loaded);
}

static void test_unsupported_version(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE source;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    void *handle;
    const unsigned char version[2] = { 2U, 0U };
    int changed;
    int close_ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    init_sample(&source);
    memset(&loaded, 0, sizeof(loaded));
    if (source.instructions == (B32_INSTRUCTION *)0 ||
        source.procedures == (B32_PROCEDURE_INFO *)0 ||
        source.instructions[1].text == (char *)0 ||
        source.procedures[0].name == (char *)0 ||
        source.procedures[0].parameters == (B32_PARAMETER_INFO *)0 ||
        source.procedures[0].parameters[0].name == (char *)0 ||
        !b32_bytecode_save(&filesystem, TEST_PATH, &source, &error)) {
        fail_test("unsupported version", "could not prepare bytecode file");
    } else {
        handle = (void *)0;
        changed = b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_BINARY,
                              &handle);
        if (changed) {
            changed = b32_fs_seek(&filesystem, handle, 4UL);
        }
        if (changed) {
            changed = b32_fs_write(&filesystem, handle, version, 2UL);
        }
        close_ok = (handle != (void *)0) ?
                   b32_fs_close(&filesystem, handle) : 0;
        if (!changed || !close_ok ||
            b32_bytecode_load(&filesystem, TEST_PATH, &loaded, &error) ||
            error != B32_BCIO_ERROR_VERSION) {
            fail_test("unsupported version", "unsupported major version was not rejected");
        }
    }
    b32_bytecode_destroy(&loaded);
    b32_bytecode_destroy(&source);
}

static void test_trailing_data_rejected(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE source;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    void *handle;
    const unsigned char extra = 0xAAU;
    int appended;
    int close_ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    init_sample(&source);
    memset(&loaded, 0, sizeof(loaded));
    if (source.instructions == (B32_INSTRUCTION *)0 ||
        source.procedures == (B32_PROCEDURE_INFO *)0 ||
        source.instructions[1].text == (char *)0 ||
        source.procedures[0].name == (char *)0 ||
        source.procedures[0].parameters == (B32_PARAMETER_INFO *)0 ||
        source.procedures[0].parameters[0].name == (char *)0 ||
        !b32_bytecode_save(&filesystem, TEST_PATH, &source, &error)) {
        fail_test("trailing data", "could not prepare bytecode file");
    } else {
        handle = (void *)0;
        appended = b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_APPEND,
                               &handle);
        if (appended) {
            appended = b32_fs_write(&filesystem, handle, &extra, 1UL);
        }
        close_ok = (handle != (void *)0) ?
                   b32_fs_close(&filesystem, handle) : 0;
        if (!appended || !close_ok ||
            b32_bytecode_load(&filesystem, TEST_PATH, &loaded, &error) ||
            error != B32_BCIO_ERROR_FORMAT) {
            fail_test("trailing data", "extra bytes after payload were accepted");
        }
    }
    b32_bytecode_destroy(&loaded);
    b32_bytecode_destroy(&source);
}

static void test_invalid_opcode_not_saved(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE invalid;
    B32_BYTECODE_IO_ERROR error;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&invalid, 0, sizeof(invalid));
    invalid.instructions = (B32_INSTRUCTION *)b32_memory_alloc(
        (unsigned long)sizeof(B32_INSTRUCTION));
    if (invalid.instructions == (B32_INSTRUCTION *)0) {
        fail_test("invalid bytecode", "allocation failed");
        return;
    }
    memset(invalid.instructions, 0, sizeof(B32_INSTRUCTION));
    invalid.instruction_count = 1UL;
    invalid.instruction_capacity = 1UL;
    invalid.instructions[0].opcode = (B32_OPCODE)65535;
    if (b32_bytecode_save(&filesystem, BAD_PATH, &invalid, &error) ||
        error != B32_BCIO_ERROR_INVALID_BYTECODE) {
        fail_test("invalid bytecode", "invalid opcode was serialized");
    }
    b32_bytecode_destroy(&invalid);
}

static void test_bad_jump_target_not_saved(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE invalid;
    B32_BYTECODE_IO_ERROR error;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&invalid, 0, sizeof(invalid));
    invalid.instructions = (B32_INSTRUCTION *)b32_memory_alloc(
        (unsigned long)sizeof(B32_INSTRUCTION));
    if (invalid.instructions == (B32_INSTRUCTION *)0) {
        fail_test("bad jump target", "allocation failed");
        return;
    }
    memset(invalid.instructions, 0, sizeof(B32_INSTRUCTION));
    invalid.instruction_count = 1UL;
    invalid.instruction_capacity = 1UL;
    invalid.instructions[0].opcode = BC_JUMP;
    invalid.instructions[0].operand = 1UL;
    if (b32_bytecode_save(&filesystem, BAD_PATH, &invalid, &error) ||
        error != B32_BCIO_ERROR_INVALID_BYTECODE) {
        fail_test("bad jump target", "out-of-range jump target was serialized");
    }
    b32_bytecode_destroy(&invalid);
}

static void test_incomplete_procedure_table_not_saved(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE invalid;
    B32_BYTECODE_IO_ERROR error;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&invalid, 0, sizeof(invalid));
    invalid.instructions = (B32_INSTRUCTION *)b32_memory_alloc(
        (unsigned long)sizeof(B32_INSTRUCTION));
    invalid.procedures = (B32_PROCEDURE_INFO *)b32_memory_alloc(
        2UL * (unsigned long)sizeof(B32_PROCEDURE_INFO));
    if (invalid.instructions == (B32_INSTRUCTION *)0 ||
        invalid.procedures == (B32_PROCEDURE_INFO *)0) {
        fail_test("incomplete procedure table", "allocation failed");
        b32_bytecode_destroy(&invalid);
        return;
    }
    memset(invalid.instructions, 0, sizeof(B32_INSTRUCTION));
    memset(invalid.procedures, 0, 2U * sizeof(B32_PROCEDURE_INFO));
    invalid.instruction_count = 1UL;
    invalid.instruction_capacity = 1UL;
    invalid.instructions[0].opcode = BC_HALT;
    invalid.procedure_count = 2UL;
    invalid.procedure_capacity = 2UL;
    invalid.procedures[0].name = (char *)b32_memory_alloc(4UL);
    if (invalid.procedures[0].name != (char *)0) {
        memcpy(invalid.procedures[0].name, "ONE", 4U);
    }
    invalid.procedures[0].name_length = 3UL;
    invalid.procedures[0].entry = 0UL;
    invalid.procedures[0].return_type = B32_TYPE_DYNAMIC;
    if (invalid.procedures[0].name == (char *)0 ||
        b32_bytecode_save(&filesystem, BAD_PATH, &invalid, &error) ||
        error != B32_BCIO_ERROR_INVALID_BYTECODE) {
        fail_test("incomplete procedure table", "missing procedure metadata was accepted");
    }
    b32_bytecode_destroy(&invalid);
}



static void test_stage14_version_1_0_backward_compatibility(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = b32_bytecode_load(&filesystem,
        "tests/bytecode/fixtures/hello_stage14_v1_0.b32",
        &loaded, &error);
    if (!ok) {
        fail_test("Stage 14 v1.0 compatibility",
                  b32_bytecode_io_error_string(error));
    } else if (loaded.instruction_count == 0UL ||
               loaded.data_count != 0UL) {
        fail_test("Stage 14 v1.0 compatibility",
                  "legacy file did not load with an empty DATA pool");
    }
    b32_bytecode_destroy(&loaded);
}

static void test_string_data_reserved_integer_must_be_zero(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE invalid;
    B32_BYTECODE_IO_ERROR error;
    int saved;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    init_sample(&invalid);
    saved = 0;
    if (invalid.instructions == (B32_INSTRUCTION *)0 ||
        invalid.procedures == (B32_PROCEDURE_INFO *)0 ||
        invalid.data_items == (B32_DATA_ITEM *)0 ||
        invalid.procedures[0].name == (char *)0 ||
        invalid.procedures[0].parameters == (B32_PARAMETER_INFO *)0 ||
        invalid.procedures[0].parameters[0].name == (char *)0 ||
        invalid.instructions[1].text == (char *)0 ||
        invalid.data_items[1].text == (char *)0) {
        fail_test("STRING DATA reserved integer", "could not allocate sample");
    } else {
        invalid.data_items[1].integer = 1L;
        saved = b32_bytecode_save(&filesystem, BAD_PATH, &invalid, &error);
        if (saved || error != B32_BCIO_ERROR_INVALID_BYTECODE) {
            fail_test("STRING DATA reserved integer",
                      "nonzero integer field in STRING DATA was accepted");
        }
    }
    b32_bytecode_destroy(&invalid);
}


static void test_stage15_version_1_1_backward_compatibility(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = b32_bytecode_load(&filesystem,
        "tests/bytecode/fixtures/hello_stage15_v1_1.b32",
        &loaded, &error);
    if (!ok) {
        fail_test("Stage 15 v1.1 compatibility",
                  b32_bytecode_io_error_string(error));
    } else if (loaded.instruction_count == 0UL || loaded.data_count != 0UL) {
        fail_test("Stage 15 v1.1 compatibility",
                  "legacy v1.1 file did not load correctly");
    }
    b32_bytecode_destroy(&loaded);
}


static void test_stage17_version_1_3_backward_compatibility(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = b32_bytecode_load(&filesystem,
        "tests/bytecode/fixtures/stage17_v1_3.b32",
        &loaded, &error);
    if (!ok) {
        fail_test("Stage 17 v1.3 compatibility",
                  b32_bytecode_io_error_string(error));
    } else if (loaded.instruction_count == 0UL || loaded.data_count != 0UL) {
        fail_test("Stage 17 v1.3 compatibility",
                  "legacy v1.3 file did not load correctly");
    }
    b32_bytecode_destroy(&loaded);
}

static void test_stage19_version_1_4_backward_compatibility(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = b32_bytecode_load(&filesystem,
        "tests/bytecode/fixtures/stage19_v1_4.b32",
        &loaded, &error);
    if (!ok) {
        fail_test("Stage 19 v1.4 compatibility",
                  b32_bytecode_io_error_string(error));
    } else if (loaded.instruction_count == 0UL || loaded.data_count != 0UL) {
        fail_test("Stage 19 v1.4 compatibility",
                  "current v1.4 file did not load correctly");
    }
    b32_bytecode_destroy(&loaded);
}

static void test_stage16_version_1_2_backward_compatibility(void)
{
    B32_FILESYSTEM filesystem;
    B32_BYTECODE loaded;
    B32_BYTECODE_IO_ERROR error;
    int ok;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    memset(&loaded, 0, sizeof(loaded));
    ok = b32_bytecode_load(&filesystem,
        "tests/bytecode/fixtures/hello_stage16_v1_2.b32",
        &loaded, &error);
    if (!ok) {
        fail_test("Stage 16 v1.2 compatibility",
                  b32_bytecode_io_error_string(error));
    } else if (loaded.instruction_count == 0UL) {
        fail_test("Stage 16 v1.2 compatibility",
                  "legacy v1.2 file did not load with instructions");
    }
    b32_bytecode_destroy(&loaded);
}

int main(void)
{
    test_round_trip();
    test_checksum_rejected();
    test_truncated_file();
    test_unsupported_version();
    test_trailing_data_rejected();
    test_invalid_opcode_not_saved();
    test_bad_jump_target_not_saved();
    test_incomplete_procedure_table_not_saved();
    test_string_data_reserved_integer_must_be_zero();
    test_stage14_version_1_0_backward_compatibility();
    test_stage15_version_1_1_backward_compatibility();
    test_stage16_version_1_2_backward_compatibility();
    test_stage17_version_1_3_backward_compatibility();
    test_stage19_version_1_4_backward_compatibility();
    if (failures == 0UL) {
        printf("PASS: %lu bytecode I/O test groups completed.\n", tests_run);
        return 0;
    }
    printf("FAIL: %lu of %lu bytecode I/O test groups failed.\n",
           failures, tests_run);
    return 1;
}
