#ifndef BASIC32_LEXER_H
#define BASIC32_LEXER_H

/*
 * BASIC-32 lexer public interface.
 * Compatible with ISO C89 / ANSI C.
 *
 * The lexer does not allocate memory. TOKEN.text points into the source
 * buffer supplied to lexer_init(); that buffer must remain valid while
 * tokens are being inspected.
 */

typedef enum {
    TOK_EOF = 0,
    TOK_EOL,
    TOK_ERROR,

    TOK_LINE_NUMBER,
    TOK_IDENTIFIER,
    TOK_INTEGER_LITERAL,
    TOK_FLOAT_LITERAL,
    TOK_STRING_LITERAL,

    /* Statements and declarations. */
    TOK_PRINT,
    TOK_INPUT,
    TOK_LINE,
    TOK_LET,
    TOK_DIM,
    TOK_AS,
    TOK_INTEGER,
    TOK_DOUBLE,
    TOK_STRING,
    TOK_GLOBAL,

    /* Structured control flow. */
    TOK_IF,
    TOK_THEN,
    TOK_ELSE,
    TOK_END,
    TOK_FOR,
    TOK_TO,
    TOK_STEP,
    TOK_NEXT,
    TOK_WHILE,
    TOK_WEND,
    TOK_DO,
    TOK_LOOP,
    TOK_UNTIL,
    TOK_EXIT,

    /* Procedures and functions. */
    TOK_SUB,
    TOK_FUNCTION,
    TOK_CALL,
    TOK_GOTO,
    TOK_GOSUB,
    TOK_RETURN,
    TOK_STOP,
    TOK_REM,

    /* Data statements. */
    TOK_DATA,
    TOK_READ,
    TOK_RESTORE,

    /* Console and video. */
    TOK_CLS,
    TOK_COLOR,
    TOK_LOCATE,

    /* File operations. */
    TOK_OPEN,
    TOK_CLOSE,
    TOK_OUTPUT,
    TOK_APPEND,
    TOK_BINARY,
    TOK_EOF_FUNCTION,
    TOK_GET,
    TOK_PUT,

    /* Error handling. */
    TOK_ON,
    TOK_ERROR_HANDLER,
    TOK_RESUME,
    TOK_RANDOMIZE,

    /* Selection statement. */
    TOK_SELECT,
    TOK_CASE,
    TOK_IS,
    TOK_OPTION,
    TOK_BASE,

    /* Logical and arithmetic word operators. */
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_XOR,
    TOK_MOD,

    /* Predefined logical constants. */
    TOK_TRUE,
    TOK_FALSE,

    /* Operators. */
    TOK_PLUS,
    TOK_MINUS,
    TOK_MULTIPLY,
    TOK_DIVIDE,
    TOK_POWER,

    TOK_EQUAL,
    TOK_NOT_EQUAL,
    TOK_LESS,
    TOK_GREATER,
    TOK_LESS_EQUAL,
    TOK_GREATER_EQUAL,

    /* Punctuation. */
    TOK_LEFT_PAREN,
    TOK_RIGHT_PAREN,
    TOK_COMMA,
    TOK_SEMICOLON,
    TOK_COLON,
    TOK_HASH

} TOKEN_TYPE;

typedef enum {
    LEXER_ERROR_NONE = 0,
    LEXER_ERROR_INVALID_CHARACTER,
    LEXER_ERROR_INTEGER_OVERFLOW,
    LEXER_ERROR_IDENTIFIER_TOO_LONG,
    LEXER_ERROR_INVALID_IDENTIFIER,
    LEXER_ERROR_UNTERMINATED_STRING,
    LEXER_ERROR_INVALID_STRING_CHARACTER
} LEXER_ERROR;

typedef struct {
    TOKEN_TYPE type;

    /* Raw token spelling, as a non-owning slice of the source buffer. */
    const char *text;
    unsigned long length;
    unsigned long offset;

    /* Magnitude for integer literals and line numbers. */
    unsigned long integer;

    /* One-based source location. */
    unsigned long line;
    unsigned long column;
} TOKEN;

typedef struct {
    const char *source;
    unsigned long position;
    unsigned long line;
    unsigned long column;

    int at_line_start;
    int line_has_tokens;
    int final_eol_emitted;
    int skip_to_eol;

    LEXER_ERROR error;
    unsigned long error_line;
    unsigned long error_column;
} LEXER;

void lexer_init(LEXER *lexer, const char *source);
TOKEN lexer_next_token(LEXER *lexer);
void lexer_destroy(LEXER *lexer);
const char *lexer_error_string(LEXER_ERROR error);
const char *lexer_token_name(TOKEN_TYPE type);

#endif
