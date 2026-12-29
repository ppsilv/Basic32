#include <stdio.h>
#include <string.h>

#include "fs.h"

#define TEST_PATH "build/test_fs_temp.dat"
#define BINARY_PATH "build/test_fs_binary.dat"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static void test_text_write_read(void)
{
    B32_FILESYSTEM filesystem;
    void *handle;
    unsigned char buffer[32];
    long count;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_OUTPUT, &handle) ||
        !b32_fs_write(&filesystem, handle,
                      (const unsigned char *)"ALPHA\nBETA\n", 11UL) ||
        !b32_fs_close(&filesystem, handle)) {
        fail_test("text write/read", "could not create text file");
        return;
    }
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_INPUT, &handle)) {
        fail_test("text write/read", "could not open text file for reading");
        remove(TEST_PATH);
        return;
    }
    memset(buffer, 0, sizeof(buffer));
    count = b32_fs_read(&filesystem, handle, buffer, 5UL);
    if (count != 5L || memcmp(buffer, "ALPHA", 5U) != 0) {
        fail_test("text write/read", "read content did not match");
    }
    if (!b32_fs_close(&filesystem, handle)) {
        fail_test("text write/read", "close failed");
    }
    remove(TEST_PATH);
}

static void test_append_mode(void)
{
    B32_FILESYSTEM filesystem;
    void *handle;
    unsigned char buffer[8];
    long count;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_OUTPUT, &handle) ||
        !b32_fs_write(&filesystem, handle,
                      (const unsigned char *)"A", 1UL) ||
        !b32_fs_close(&filesystem, handle)) {
        fail_test("append mode", "initial output failed");
        return;
    }
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_APPEND, &handle) ||
        !b32_fs_write(&filesystem, handle,
                      (const unsigned char *)"B", 1UL) ||
        !b32_fs_close(&filesystem, handle)) {
        fail_test("append mode", "append failed");
        remove(TEST_PATH);
        return;
    }
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_INPUT, &handle)) {
        fail_test("append mode", "reopen failed");
        remove(TEST_PATH);
        return;
    }
    memset(buffer, 0, sizeof(buffer));
    count = b32_fs_read(&filesystem, handle, buffer, 2UL);
    if (count != 2L || memcmp(buffer, "AB", 2U) != 0) {
        fail_test("append mode", "append data did not appear at end");
    }
    (void)b32_fs_close(&filesystem, handle);
    remove(TEST_PATH);
}

static void test_binary_seek_and_tell(void)
{
    B32_FILESYSTEM filesystem;
    void *handle;
    unsigned long position;
    unsigned char data[4];
    long count;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, BINARY_PATH, B32_FS_MODE_BINARY,
                     &handle) ||
        !b32_fs_write(&filesystem, handle,
                      (const unsigned char *)"ABCD", 4UL) ||
        !b32_fs_tell(&filesystem, handle, &position) || position != 4UL ||
        !b32_fs_seek(&filesystem, handle, 1UL)) {
        fail_test("binary seek/tell", "write, tell or seek failed");
        if (handle != (void *)0) {
            (void)b32_fs_close(&filesystem, handle);
        }
        remove(BINARY_PATH);
        return;
    }
    count = b32_fs_read(&filesystem, handle, data, 2UL);
    if (count != 2L || data[0] != (unsigned char)'B' ||
        data[1] != (unsigned char)'C' ||
        !b32_fs_tell(&filesystem, handle, &position) || position != 3UL) {
        fail_test("binary seek/tell", "seek position or read content incorrect");
    }
    (void)b32_fs_close(&filesystem, handle);
    remove(BINARY_PATH);
}

static void test_eof_preserves_position(void)
{
    B32_FILESYSTEM filesystem;
    void *handle;
    int at_eof;
    unsigned char byte;
    long count;

    tests_run++;
    b32_filesystem_init_stdio(&filesystem);
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_OUTPUT, &handle) ||
        !b32_fs_write(&filesystem, handle,
                      (const unsigned char *)"Z", 1UL) ||
        !b32_fs_close(&filesystem, handle)) {
        fail_test("EOF position", "could not create file");
        return;
    }
    handle = (void *)0;
    if (!b32_fs_open(&filesystem, TEST_PATH, B32_FS_MODE_INPUT, &handle) ||
        !b32_fs_eof(&filesystem, handle, &at_eof) || at_eof) {
        fail_test("EOF position", "EOF should be false before reading");
    } else {
        count = b32_fs_read(&filesystem, handle, &byte, 1UL);
        if (count != 1L || byte != (unsigned char)'Z' ||
            !b32_fs_eof(&filesystem, handle, &at_eof) || !at_eof) {
            fail_test("EOF position", "EOF should be true after reading");
        }
    }
    if (handle != (void *)0) {
        (void)b32_fs_close(&filesystem, handle);
    }
    remove(TEST_PATH);
}

static void test_missing_callbacks(void)
{
    B32_FILESYSTEM filesystem;
    void *handle;
    unsigned char byte;

    tests_run++;
    memset(&filesystem, 0, sizeof(filesystem));
    handle = (void *)0;
    if (b32_fs_open(&filesystem, "x", B32_FS_MODE_INPUT, &handle) ||
        b32_fs_read(&filesystem, (void *)1, &byte, 1UL) != -1L ||
        b32_fs_write(&filesystem, (void *)1, &byte, 1UL)) {
        fail_test("missing callbacks", "missing backend callback was accepted");
    }
}

int main(void)
{
    test_text_write_read();
    test_append_mode();
    test_binary_seek_and_tell();
    test_eof_preserves_position();
    test_missing_callbacks();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu filesystem test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu filesystem test groups completed.\n", tests_run);
    return 0;
}
