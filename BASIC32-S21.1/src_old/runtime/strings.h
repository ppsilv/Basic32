#ifndef BASIC32_STRINGS_H
#define BASIC32_STRINGS_H

/*
 * BASIC-32 intrinsic string operations.
 * ANSI C89. Strings are byte sequences; returned buffers are allocated with
 * b32_memory_alloc() and must be released with b32_memory_free().
 */

typedef enum {
    B32_STRING_OK = 0,
    B32_STRING_INVALID_ARGUMENT,
    B32_STRING_OUT_OF_MEMORY,
    B32_STRING_OVERFLOW,
    B32_STRING_INVALID_NUMBER
} B32_STRING_STATUS;

B32_STRING_STATUS b32_string_len(const char *text, unsigned long length,
                                 long *result);
B32_STRING_STATUS b32_string_left(const char *text, unsigned long length,
                                  long count, char **result,
                                  unsigned long *result_length);
B32_STRING_STATUS b32_string_right(const char *text, unsigned long length,
                                   long count, char **result,
                                   unsigned long *result_length);
B32_STRING_STATUS b32_string_mid(const char *text, unsigned long length,
                                 long start, int has_count, long count,
                                 char **result,
                                 unsigned long *result_length);
B32_STRING_STATUS b32_string_instr(long start,
                                   const char *text, unsigned long length,
                                   const char *search,
                                   unsigned long search_length,
                                   long *result);
B32_STRING_STATUS b32_string_chr(long character, char **result,
                                 unsigned long *result_length);
B32_STRING_STATUS b32_string_asc(const char *text, unsigned long length,
                                 long *result);
B32_STRING_STATUS b32_string_str(long value, char **result,
                                 unsigned long *result_length);
B32_STRING_STATUS b32_string_val(const char *text, unsigned long length,
                                 long *result);
B32_STRING_STATUS b32_string_space(long count, char **result,
                                   unsigned long *result_length);
B32_STRING_STATUS b32_string_repeat(long count, int character,
                                    char **result,
                                    unsigned long *result_length);
B32_STRING_STATUS b32_string_case(const char *text, unsigned long length,
                                  int upper, char **result,
                                  unsigned long *result_length);
B32_STRING_STATUS b32_string_trim(const char *text, unsigned long length,
                                  int trim_left, int trim_right,
                                  char **result,
                                  unsigned long *result_length);
B32_STRING_STATUS b32_string_reverse(const char *text, unsigned long length,
                                     char **result,
                                     unsigned long *result_length);
B32_STRING_STATUS b32_string_format_base(long value, unsigned int base,
                                         char **result,
                                         unsigned long *result_length);
B32_STRING_STATUS b32_string_parse_base(const char *text,
                                        unsigned long length,
                                        unsigned int base, long *result);

#endif
