#include <stdio.h>
#include <string.h>

#include "lexer.h"

static int failures = 0;
static int tests_run = 0;

static void report_failure(const char *test_name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", test_name, message);
}

static void expect_sequence(const char *test_name,
                            const char *source,
                            const TOKEN_TYPE *expected,
                            unsigned long expected_count)
{
    LEXER lexer;
    TOKEN token;
    unsigned long index;

    tests_run++;
    lexer_init(&lexer, source);
    index = 0UL;

    for (;;) {
        token = lexer_next_token(&lexer);
        if (index >= expected_count) {
            report_failure(test_name, "lexer returned more tokens than expected");
            break;
        }
        if (token.type != expected[index]) {
            printf("  token %lu: expected %s, received %s\n",
                   index,
                   lexer_token_name(expected[index]),
                   lexer_token_name(token.type));
            report_failure(test_name, "token type mismatch");
            break;
        }
        index++;
        if (token.type == TOK_EOF || token.type == TOK_ERROR) {
            break;
        }
    }

    if (index != expected_count) {
        report_failure(test_name, "token count mismatch");
    }

    if (lexer.error != LEXER_ERROR_NONE &&
        expected[expected_count - 1UL] != TOK_ERROR) {
        printf("  lexer error at %lu:%lu: %s\n",
               lexer.error_line,
               lexer.error_column,
               lexer_error_string(lexer.error));
        report_failure(test_name, "unexpected lexer error");
    }

    lexer_destroy(&lexer);
}

static void test_basic_program(void)
{
    static const char source[] =
        "10 PRINT \"HELLO \"\"WORLD\"\"\"\n"
        "20 total_count = 100 + 200\n"
        "30 IF total_count >= 300 THEN PRINT total_count\n";
    static const TOKEN_TYPE expected[] = {
        TOK_LINE_NUMBER, TOK_PRINT, TOK_STRING_LITERAL, TOK_EOL,
        TOK_LINE_NUMBER, TOK_IDENTIFIER, TOK_EQUAL,
        TOK_INTEGER_LITERAL, TOK_PLUS, TOK_INTEGER_LITERAL, TOK_EOL,
        TOK_LINE_NUMBER, TOK_IF, TOK_IDENTIFIER, TOK_GREATER_EQUAL,
        TOK_INTEGER_LITERAL, TOK_THEN, TOK_PRINT, TOK_IDENTIFIER,
        TOK_EOL, TOK_EOF
    };

    expect_sequence("basic program", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_case_and_identifiers(void)
{
    static const char source[] =
        "PrInTaBlE = 10\n"
        "MiXeD_Name2$ = \"x\"\n";
    static const TOKEN_TYPE expected[] = {
        TOK_IDENTIFIER, TOK_EQUAL, TOK_INTEGER_LITERAL, TOK_EOL,
        TOK_IDENTIFIER, TOK_EQUAL, TOK_STRING_LITERAL, TOK_EOL, TOK_EOF
    };

    expect_sequence("case and identifiers", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_comments(void)
{
    static const char source[] =
        "REM this line is a comment\n"
        "PRINT 1 ' trailing comment\n";
    static const TOKEN_TYPE expected[] = {
        TOK_REM, TOK_EOL,
        TOK_PRINT, TOK_INTEGER_LITERAL, TOK_EOL,
        TOK_EOF
    };

    expect_sequence("comments", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_operators(void)
{
    static const char source[] = "A<>B AND C<=D OR E>=F XOR NOT G\n";
    static const TOKEN_TYPE expected[] = {
        TOK_IDENTIFIER, TOK_NOT_EQUAL, TOK_IDENTIFIER, TOK_AND,
        TOK_IDENTIFIER, TOK_LESS_EQUAL, TOK_IDENTIFIER, TOK_OR,
        TOK_IDENTIFIER, TOK_GREATER_EQUAL, TOK_IDENTIFIER, TOK_XOR,
        TOK_NOT, TOK_IDENTIFIER, TOK_EOL, TOK_EOF
    };

    expect_sequence("operators", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_line_number_context(void)
{
    static const char source[] = "10:PRINT 10 + 20\n";
    static const TOKEN_TYPE expected[] = {
        TOK_LINE_NUMBER, TOK_COLON, TOK_PRINT,
        TOK_INTEGER_LITERAL, TOK_PLUS, TOK_INTEGER_LITERAL,
        TOK_EOL, TOK_EOF
    };

    expect_sequence("line number context", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}


static void test_keyword_table(void)
{
    static const char source[] =
        "PRINT INPUT LINE LET DIM AS INTEGER STRING GLOBAL "
        "IF THEN ELSE END FOR TO STEP NEXT WHILE WEND DO LOOP UNTIL EXIT "
        "SUB FUNCTION CALL GOTO GOSUB RETURN STOP DATA READ RESTORE "
        "CLS COLOR LOCATE OPEN CLOSE OUTPUT APPEND BINARY GET PUT "
        "ON ERROR RESUME SELECT CASE AND OR NOT XOR MOD TRUE FALSE REM ignored\n";
    static const TOKEN_TYPE expected[] = {
        TOK_PRINT, TOK_INPUT, TOK_LINE, TOK_LET, TOK_DIM, TOK_AS,
        TOK_INTEGER, TOK_STRING, TOK_GLOBAL,
        TOK_IF, TOK_THEN, TOK_ELSE, TOK_END, TOK_FOR, TOK_TO, TOK_STEP,
        TOK_NEXT, TOK_WHILE, TOK_WEND, TOK_DO, TOK_LOOP, TOK_UNTIL, TOK_EXIT,
        TOK_SUB, TOK_FUNCTION, TOK_CALL, TOK_GOTO, TOK_GOSUB, TOK_RETURN,
        TOK_STOP, TOK_DATA, TOK_READ, TOK_RESTORE, TOK_CLS, TOK_COLOR, TOK_LOCATE,
        TOK_OPEN, TOK_CLOSE, TOK_OUTPUT, TOK_APPEND, TOK_BINARY, TOK_GET,
        TOK_PUT, TOK_ON, TOK_ERROR_HANDLER, TOK_RESUME, TOK_SELECT, TOK_CASE,
        TOK_AND, TOK_OR, TOK_NOT, TOK_XOR, TOK_MOD, TOK_TRUE, TOK_FALSE,
        TOK_REM, TOK_EOL, TOK_EOF
    };

    expect_sequence("keyword table", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_max_identifier(void)
{
    static const char source[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ12345 = 1\n";
    LEXER lexer;
    TOKEN token;

    tests_run++;
    lexer_init(&lexer, source);
    token = lexer_next_token(&lexer);
    if (token.type != TOK_IDENTIFIER || token.length != 31UL) {
        report_failure("maximum identifier", "31-character identifier was rejected");
    }
    lexer_destroy(&lexer);
}

static void test_carriage_return_lines(void)
{
    static const char source[] = "A = 1\rB = 2\r";
    static const TOKEN_TYPE expected[] = {
        TOK_IDENTIFIER, TOK_EQUAL, TOK_INTEGER_LITERAL, TOK_EOL,
        TOK_IDENTIFIER, TOK_EQUAL, TOK_INTEGER_LITERAL, TOK_EOL, TOK_EOF
    };

    expect_sequence("CR-only line endings", source, expected,
                    (unsigned long)(sizeof(expected) / sizeof(expected[0])));
}

static void test_token_values_and_locations(void)
{
    static const char source[] = "  PRINT 2147483648\r\nPRINT 7";
    LEXER lexer;
    TOKEN token;

    tests_run++;
    lexer_init(&lexer, source);

    token = lexer_next_token(&lexer);
    if (token.type != TOK_PRINT || token.line != 1UL ||
        token.column != 3UL || token.offset != 2UL) {
        report_failure("values and locations", "PRINT location is incorrect");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_INTEGER_LITERAL || token.integer != 2147483648UL ||
        token.length != 10UL) {
        report_failure("values and locations", "integer magnitude/span is incorrect");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_EOL) {
        report_failure("values and locations", "CRLF was not returned as EOL");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_PRINT || token.line != 2UL || token.column != 1UL) {
        report_failure("values and locations", "line/column after CRLF is incorrect");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_INTEGER_LITERAL || token.integer != 7UL) {
        report_failure("values and locations", "second integer is incorrect");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_EOL) {
        report_failure("values and locations", "final synthetic EOL is missing");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_EOF) {
        report_failure("values and locations", "EOF is missing after final EOL");
    }

    lexer_destroy(&lexer);
}

static void test_string_spelling(void)
{
    static const char source[] = "A$ = \"say \"\"hello\"\"\"\n";
    LEXER lexer;
    TOKEN token;

    tests_run++;
    lexer_init(&lexer, source);
    token = lexer_next_token(&lexer);
    if (token.type != TOK_IDENTIFIER || token.length != 2UL ||
        strncmp(token.text, "A$", 2U) != 0) {
        report_failure("string spelling", "string variable suffix is incorrect");
    }

    token = lexer_next_token(&lexer);
    token = lexer_next_token(&lexer);
    if (token.type != TOK_STRING_LITERAL ||
        strncmp(token.text, "\"say \"\"hello\"\"\"", token.length) != 0) {
        report_failure("string spelling", "escaped quote spelling is incorrect");
    }

    lexer_destroy(&lexer);
}

static void expect_error(const char *test_name,
                         const char *source,
                         LEXER_ERROR expected_error)
{
    LEXER lexer;
    TOKEN token;

    tests_run++;
    lexer_init(&lexer, source);

    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOK_ERROR && token.type != TOK_EOF);

    if (token.type != TOK_ERROR) {
        report_failure(test_name, "expected TOK_ERROR");
    } else if (lexer.error != expected_error) {
        printf("  expected error %s, received %s\n",
               lexer_error_string(expected_error),
               lexer_error_string(lexer.error));
        report_failure(test_name, "wrong lexer error code");
    }

    token = lexer_next_token(&lexer);
    if (token.type != TOK_EOF) {
        report_failure(test_name, "lexer did not stop after an error");
    }

    lexer_destroy(&lexer);
}

int main(void)
{
    static const char too_long_identifier[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ123456 = 1\n";

    test_basic_program();
    test_case_and_identifiers();
    test_comments();
    test_operators();
    test_line_number_context();
    test_keyword_table();
    test_max_identifier();
    test_carriage_return_lines();
    test_token_values_and_locations();
    test_string_spelling();

    expect_error("integer overflow", "A = 2147483649\n",
                 LEXER_ERROR_INTEGER_OVERFLOW);
    expect_error("identifier too long", too_long_identifier,
                 LEXER_ERROR_IDENTIFIER_TOO_LONG);
    expect_error("invalid identifier", "A$B = 1\n",
                 LEXER_ERROR_INVALID_IDENTIFIER);
    expect_error("unterminated string", "A$ = \"NO END\n",
                 LEXER_ERROR_UNTERMINATED_STRING);
    expect_error("invalid character", "A = @\n",
                 LEXER_ERROR_INVALID_CHARACTER);

    if (failures == 0) {
        printf("PASS: %d lexer test groups completed.\n", tests_run);
        return 0;
    }

    printf("FAIL: %d failure(s) in %d test groups.\n",
           failures, tests_run);
    return 1;
}
