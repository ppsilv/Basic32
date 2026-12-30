#include "strings.h"

#include "memory.h"

#include <string.h>

#define B32_STRING_I32_MIN (-2147483647L - 1L)
#define B32_STRING_I32_MAX 2147483647L
#define B32_STRING_I32_MIN_MAGNITUDE 2147483648UL

static int valid_text(const char *text, unsigned long length)
{
    return text != (const char *)0 || length == 0UL;
}

static B32_STRING_STATUS allocate_result(unsigned long length,
                                         char **result)
{
    if (result == (char **)0 || length == (unsigned long)(~0UL)) {
        return B32_STRING_OVERFLOW;
    }
    *result = (char *)b32_memory_alloc(length + 1UL);
    if (*result == (char *)0) {
        return B32_STRING_OUT_OF_MEMORY;
    }
    (*result)[length] = '\0';
    return B32_STRING_OK;
}

static B32_STRING_STATUS copy_range(const char *text,
                                    unsigned long start,
                                    unsigned long count,
                                    char **result,
                                    unsigned long *result_length)
{
    B32_STRING_STATUS status;

    if (result_length == (unsigned long *)0 ||
        (text == (const char *)0 && count != 0UL)) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    status = allocate_result(count, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    if (count > 0UL) {
        memcpy(*result, text + start, (size_t)count);
    }
    *result_length = count;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_len(const char *text, unsigned long length,
                                 long *result)
{
    if (!valid_text(text, length) || result == (long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    if (length > (unsigned long)B32_STRING_I32_MAX) {
        return B32_STRING_OVERFLOW;
    }
    *result = (long)length;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_left(const char *text, unsigned long length,
                                  long count, char **result,
                                  unsigned long *result_length)
{
    unsigned long actual;

    if (!valid_text(text, length) || count < 0L) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    actual = (unsigned long)count;
    if (actual > length) {
        actual = length;
    }
    return copy_range(text, 0UL, actual, result, result_length);
}

B32_STRING_STATUS b32_string_right(const char *text, unsigned long length,
                                   long count, char **result,
                                   unsigned long *result_length)
{
    unsigned long actual;

    if (!valid_text(text, length) || count < 0L) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    actual = (unsigned long)count;
    if (actual > length) {
        actual = length;
    }
    return copy_range(text, length - actual, actual, result, result_length);
}

B32_STRING_STATUS b32_string_mid(const char *text, unsigned long length,
                                 long start, int has_count, long count,
                                 char **result,
                                 unsigned long *result_length)
{
    unsigned long offset;
    unsigned long actual;

    if (!valid_text(text, length) || start < 1L ||
        (has_count && count < 0L)) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    offset = (unsigned long)start - 1UL;
    if (offset >= length) {
        return copy_range("", 0UL, 0UL, result, result_length);
    }
    actual = length - offset;
    if (has_count && (unsigned long)count < actual) {
        actual = (unsigned long)count;
    }
    return copy_range(text, offset, actual, result, result_length);
}

B32_STRING_STATUS b32_string_instr(long start,
                                   const char *text, unsigned long length,
                                   const char *search,
                                   unsigned long search_length,
                                   long *result)
{
    unsigned long offset;
    unsigned long i;

    if (!valid_text(text, length) || !valid_text(search, search_length) ||
        start < 1L || result == (long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    offset = (unsigned long)start - 1UL;
    if (offset > length) {
        *result = 0L;
        return B32_STRING_OK;
    }
    if (search_length == 0UL) {
        if (offset + 1UL > (unsigned long)B32_STRING_I32_MAX) {
            return B32_STRING_OVERFLOW;
        }
        *result = (long)(offset + 1UL);
        return B32_STRING_OK;
    }
    if (search_length > length - offset) {
        *result = 0L;
        return B32_STRING_OK;
    }
    i = offset;
    while (i <= length - search_length) {
        if (memcmp(text + i, search, (size_t)search_length) == 0) {
            if (i + 1UL > (unsigned long)B32_STRING_I32_MAX) {
                return B32_STRING_OVERFLOW;
            }
            *result = (long)(i + 1UL);
            return B32_STRING_OK;
        }
        i++;
    }
    *result = 0L;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_chr(long character, char **result,
                                 unsigned long *result_length)
{
    B32_STRING_STATUS status;

    if (character < 0L || character > 255L ||
        result_length == (unsigned long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    status = allocate_result(1UL, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    (*result)[0] = (char)(unsigned char)character;
    *result_length = 1UL;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_asc(const char *text, unsigned long length,
                                 long *result)
{
    if (!valid_text(text, length) || length == 0UL ||
        result == (long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    *result = (long)(unsigned char)text[0];
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_str(long value, char **result,
                                 unsigned long *result_length)
{
    char buffer[12];
    unsigned long position;
    unsigned long digits;
    unsigned long magnitude;
    int negative;
    B32_STRING_STATUS status;

    if (result_length == (unsigned long *)0 ||
        value < B32_STRING_I32_MIN || value > B32_STRING_I32_MAX) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    negative = (value < 0L);
    magnitude = negative ? (unsigned long)(-(value + 1L)) + 1UL :
                (unsigned long)value;
    digits = 0UL;
    do {
        buffer[digits++] = (char)('0' + (magnitude % 10UL));
        magnitude /= 10UL;
    } while (magnitude != 0UL && digits < 11UL);
    position = 0UL;
    status = allocate_result(digits + (negative ? 1UL : 0UL), result);
    if (status != B32_STRING_OK) {
        return status;
    }
    if (negative) {
        (*result)[position++] = '-';
    }
    while (digits > 0UL) {
        (*result)[position++] = buffer[--digits];
    }
    *result_length = position;
    return B32_STRING_OK;
}

static int is_space_char(int ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' ||
           ch == '\f' || ch == '\v';
}

B32_STRING_STATUS b32_string_val(const char *text, unsigned long length,
                                 long *result)
{
    unsigned long position;
    unsigned long magnitude;
    unsigned long limit;
    int negative;
    int digit;

    if (!valid_text(text, length) || result == (long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    position = 0UL;
    while (position < length && is_space_char((unsigned char)text[position])) {
        position++;
    }
    negative = 0;
    if (position < length &&
        (text[position] == '+' || text[position] == '-')) {
        negative = (text[position] == '-');
        position++;
    }
    limit = negative ? B32_STRING_I32_MIN_MAGNITUDE :
            (unsigned long)B32_STRING_I32_MAX;
    magnitude = 0UL;
    if (position >= length || text[position] < '0' || text[position] > '9') {
        return B32_STRING_INVALID_NUMBER;
    }
    while (position < length && text[position] >= '0' && text[position] <= '9') {
        digit = text[position] - '0';
        if (magnitude > (limit - (unsigned long)digit) / 10UL) {
            return B32_STRING_OVERFLOW;
        }
        magnitude = magnitude * 10UL + (unsigned long)digit;
        position++;
    }
    while (position < length && is_space_char((unsigned char)text[position])) {
        position++;
    }
    if (position != length) {
        return B32_STRING_INVALID_NUMBER;
    }
    if (negative) {
        if (magnitude == B32_STRING_I32_MIN_MAGNITUDE) {
            *result = B32_STRING_I32_MIN;
        } else {
            *result = -(long)magnitude;
        }
    } else {
        *result = (long)magnitude;
    }
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_space(long count, char **result,
                                   unsigned long *result_length)
{
    return b32_string_repeat(count, ' ', result, result_length);
}

B32_STRING_STATUS b32_string_repeat(long count, int character,
                                    char **result,
                                    unsigned long *result_length)
{
    unsigned long i;
    B32_STRING_STATUS status;

    if (count < 0L || character < 0 || character > 255 ||
        result_length == (unsigned long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    status = allocate_result((unsigned long)count, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    for (i = 0UL; i < (unsigned long)count; i++) {
        (*result)[i] = (char)(unsigned char)character;
    }
    *result_length = (unsigned long)count;
    return B32_STRING_OK;
}


static int is_trim_space(int ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' ||
           ch == '\f' || ch == '\v';
}

B32_STRING_STATUS b32_string_case(const char *text, unsigned long length,
                                  int upper, char **result,
                                  unsigned long *result_length)
{
    unsigned long i;
    int ch;
    B32_STRING_STATUS status;

    if (!valid_text(text, length) || result_length == (unsigned long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    status = allocate_result(length, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    for (i = 0UL; i < length; i++) {
        ch = (unsigned char)text[i];
        if (upper && ch >= 'a' && ch <= 'z') {
            ch -= ('a' - 'A');
        } else if (!upper && ch >= 'A' && ch <= 'Z') {
            ch += ('a' - 'A');
        }
        (*result)[i] = (char)(unsigned char)ch;
    }
    *result_length = length;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_trim(const char *text, unsigned long length,
                                  int trim_left, int trim_right,
                                  char **result,
                                  unsigned long *result_length)
{
    unsigned long start;
    unsigned long end;

    if (!valid_text(text, length) || result_length == (unsigned long *)0 ||
        (!trim_left && !trim_right)) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    start = 0UL;
    end = length;
    if (trim_left) {
        while (start < end && is_trim_space((unsigned char)text[start])) {
            start++;
        }
    }
    if (trim_right) {
        while (end > start && is_trim_space((unsigned char)text[end - 1UL])) {
            end--;
        }
    }
    return copy_range(text, start, end - start, result, result_length);
}

B32_STRING_STATUS b32_string_reverse(const char *text, unsigned long length,
                                     char **result,
                                     unsigned long *result_length)
{
    unsigned long i;
    B32_STRING_STATUS status;

    if (!valid_text(text, length) || result_length == (unsigned long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    status = allocate_result(length, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    for (i = 0UL; i < length; i++) {
        (*result)[i] = text[length - i - 1UL];
    }
    *result_length = length;
    return B32_STRING_OK;
}


B32_STRING_STATUS b32_string_format_base(long value, unsigned int base,
                                         char **result,
                                         unsigned long *result_length)
{
    static const char digits[] = "0123456789ABCDEF";
    char reversed[34];
    unsigned long magnitude;
    unsigned long count;
    unsigned long i;
    unsigned long output_length;
    int negative;
    B32_STRING_STATUS status;

    if (base != 2U && base != 8U && base != 16U) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    if (value < B32_STRING_I32_MIN || value > B32_STRING_I32_MAX ||
        result_length == (unsigned long *)0) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    negative = value < 0L;
    magnitude = negative ? (unsigned long)(-(value + 1L)) + 1UL :
                (unsigned long)value;
    count = 0UL;
    do {
        reversed[count++] = digits[magnitude % (unsigned long)base];
        magnitude /= (unsigned long)base;
    } while (magnitude != 0UL && count < (unsigned long)sizeof(reversed));
    output_length = count + (negative ? 1UL : 0UL);
    status = allocate_result(output_length, result);
    if (status != B32_STRING_OK) {
        return status;
    }
    i = 0UL;
    if (negative) {
        (*result)[i++] = '-';
    }
    while (count > 0UL) {
        (*result)[i++] = reversed[--count];
    }
    *result_length = output_length;
    return B32_STRING_OK;
}

B32_STRING_STATUS b32_string_parse_base(const char *text,
                                        unsigned long length,
                                        unsigned int base, long *result)
{
    unsigned long position;
    unsigned long magnitude;
    unsigned long limit;
    unsigned long digit_value;
    unsigned long digit_count;
    int negative;
    int ch;

    if (!valid_text(text, length) || result == (long *)0 ||
        (base != 2U && base != 8U && base != 16U)) {
        return B32_STRING_INVALID_ARGUMENT;
    }
    position = 0UL;
    while (position < length && is_space_char((unsigned char)text[position])) {
        position++;
    }
    negative = 0;
    if (position < length &&
        (text[position] == '+' || text[position] == '-')) {
        negative = text[position] == '-';
        position++;
    }
    limit = negative ? B32_STRING_I32_MIN_MAGNITUDE :
            (unsigned long)B32_STRING_I32_MAX;
    magnitude = 0UL;
    digit_count = 0UL;
    if (position >= length) {
        return B32_STRING_INVALID_NUMBER;
    }
    while (position < length) {
        ch = (unsigned char)text[position];
        if (ch >= '0' && ch <= '9') {
            digit_value = (unsigned long)(ch - '0');
        } else if (ch >= 'A' && ch <= 'F') {
            digit_value = (unsigned long)(ch - 'A' + 10);
        } else if (ch >= 'a' && ch <= 'f') {
            digit_value = (unsigned long)(ch - 'a' + 10);
        } else {
            break;
        }
        if (digit_value >= (unsigned long)base) {
            break;
        }
        if (magnitude > (limit - digit_value) / (unsigned long)base) {
            return B32_STRING_OVERFLOW;
        }
        magnitude = magnitude * (unsigned long)base + digit_value;
        digit_count++;
        position++;
    }
    if (digit_count == 0UL) {
        return B32_STRING_INVALID_NUMBER;
    }
    while (position < length && is_space_char((unsigned char)text[position])) {
        position++;
    }
    if (position != length) {
        return B32_STRING_INVALID_NUMBER;
    }
    if (negative) {
        *result = magnitude == B32_STRING_I32_MIN_MAGNITUDE ?
                  B32_STRING_I32_MIN : -(long)magnitude;
    } else {
        *result = (long)magnitude;
    }
    return B32_STRING_OK;
}
