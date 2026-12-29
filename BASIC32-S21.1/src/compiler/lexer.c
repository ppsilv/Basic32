#include "lexer.h"

#define BASIC32_MAX_IDENTIFIER_LENGTH 31UL
#define BASIC32_MAX_INTEGER_VALUE 2147483648UL
#define BASIC32_MAX_LINE_NUMBER 2147483647UL

typedef struct {
    const char *name;
    TOKEN_TYPE type;
} KEYWORD;

static const KEYWORD keywords[] = {
    { "PRINT", TOK_PRINT },
    { "INPUT", TOK_INPUT },
    { "LINE", TOK_LINE },
    { "LET", TOK_LET },
    { "DIM", TOK_DIM },
    { "AS", TOK_AS },
    { "INTEGER", TOK_INTEGER },
    { "DOUBLE", TOK_DOUBLE },
    { "STRING", TOK_STRING },
    { "GLOBAL", TOK_GLOBAL },

    { "IF", TOK_IF },
    { "THEN", TOK_THEN },
    { "ELSE", TOK_ELSE },
    { "END", TOK_END },
    { "FOR", TOK_FOR },
    { "TO", TOK_TO },
    { "STEP", TOK_STEP },
    { "NEXT", TOK_NEXT },
    { "WHILE", TOK_WHILE },
    { "WEND", TOK_WEND },
    { "DO", TOK_DO },
    { "LOOP", TOK_LOOP },
    { "UNTIL", TOK_UNTIL },
    { "EXIT", TOK_EXIT },

    { "SUB", TOK_SUB },
    { "FUNCTION", TOK_FUNCTION },
    { "CALL", TOK_CALL },
    { "GOTO", TOK_GOTO },
    { "GOSUB", TOK_GOSUB },
    { "RETURN", TOK_RETURN },
    { "STOP", TOK_STOP },
    { "REM", TOK_REM },

    { "DATA", TOK_DATA },
    { "READ", TOK_READ },
    { "RESTORE", TOK_RESTORE },

    { "CLS", TOK_CLS },
    { "COLOR", TOK_COLOR },
    { "LOCATE", TOK_LOCATE },

    { "OPEN", TOK_OPEN },
    { "CLOSE", TOK_CLOSE },
    { "OUTPUT", TOK_OUTPUT },
    { "APPEND", TOK_APPEND },
    { "BINARY", TOK_BINARY },
    { "EOF", TOK_EOF_FUNCTION },
    { "GET", TOK_GET },
    { "PUT", TOK_PUT },

    { "ON", TOK_ON },
    { "ERROR", TOK_ERROR_HANDLER },
    { "RESUME", TOK_RESUME },
    { "RANDOMIZE", TOK_RANDOMIZE },

    { "SELECT", TOK_SELECT },
    { "CASE", TOK_CASE },
    { "IS", TOK_IS },
    { "OPTION", TOK_OPTION },
    { "BASE", TOK_BASE },

    { "AND", TOK_AND },
    { "OR", TOK_OR },
    { "NOT", TOK_NOT },
    { "XOR", TOK_XOR },
    { "MOD", TOK_MOD },

    { "TRUE", TOK_TRUE },
    { "FALSE", TOK_FALSE },

    { (const char *)0, TOK_EOF }
};

static int ascii_is_alpha(int ch)
{
    return ((ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z'));
}

static int ascii_is_digit(int ch)
{
    return (ch >= '0' && ch <= '9');
}

static int ascii_is_alnum(int ch)
{
    return ascii_is_alpha(ch) || ascii_is_digit(ch);
}

static int ascii_to_upper(int ch)
{
    if (ch >= 'a' && ch <= 'z') {
        return ch - ('a' - 'A');
    }
    return ch;
}

static int ascii_equal_word(const char *text,
                            unsigned long length,
                            const char *word)
{
    unsigned long i;

    i = 0UL;
    while (i < length && word[i] != '\0') {
        if (ascii_to_upper((unsigned char)text[i]) !=
            (unsigned char)word[i]) {
            return 0;
        }
        i++;
    }

    return (i == length && word[i] == '\0');
}

static TOKEN make_token(LEXER *lexer,
                        TOKEN_TYPE type,
                        unsigned long start,
                        unsigned long start_line,
                        unsigned long start_column)
{
    TOKEN token;

    token.type = type;
    token.text = lexer->source + start;
    token.length = lexer->position - start;
    token.offset = start;
    token.integer = 0UL;
    token.line = start_line;
    token.column = start_column;

    return token;
}

static TOKEN make_empty_token(LEXER *lexer, TOKEN_TYPE type)
{
    TOKEN token;

    token.type = type;
    token.text = lexer->source + lexer->position;
    token.length = 0UL;
    token.offset = lexer->position;
    token.integer = 0UL;
    token.line = lexer->line;
    token.column = lexer->column;

    return token;
}

static TOKEN set_error(LEXER *lexer,
                       LEXER_ERROR error,
                       unsigned long start,
                       unsigned long start_line,
                       unsigned long start_column)
{
    TOKEN token;

    lexer->error = error;
    lexer->error_line = start_line;
    lexer->error_column = start_column;

    token = make_token(lexer, TOK_ERROR, start,
                       start_line, start_column);
    return token;
}

static int current_char(const LEXER *lexer)
{
    return (unsigned char)lexer->source[lexer->position];
}

static int next_char(const LEXER *lexer)
{
    return (unsigned char)lexer->source[lexer->position + 1UL];
}

static void advance_char(LEXER *lexer)
{
    if (lexer->source[lexer->position] != '\0') {
        lexer->position++;
        lexer->column++;
    }
}

static void advance_newline(LEXER *lexer)
{
    if (lexer->source[lexer->position] == '\r') {
        lexer->position++;
        if (lexer->source[lexer->position] == '\n') {
            lexer->position++;
        }
    } else if (lexer->source[lexer->position] == '\n') {
        lexer->position++;
    }

    lexer->line++;
    lexer->column = 1UL;
    lexer->at_line_start = 1;
    lexer->line_has_tokens = 0;
    lexer->skip_to_eol = 0;
}

static void skip_horizontal_space(LEXER *lexer)
{
    int ch;

    ch = current_char(lexer);
    while (ch == ' ' || ch == '\t' || ch == '\f' || ch == '\v') {
        advance_char(lexer);
        ch = current_char(lexer);
    }
}

static TOKEN_TYPE lookup_keyword(const char *text, unsigned long length)
{
    unsigned long i;

    i = 0UL;
    while (keywords[i].name != (const char *)0) {
        if (ascii_equal_word(text, length, keywords[i].name)) {
            return keywords[i].type;
        }
        i++;
    }

    return TOK_IDENTIFIER;
}

static int is_line_number_candidate(const LEXER *lexer)
{
    unsigned long p;
    int ch;

    if (!lexer->at_line_start) {
        return 0;
    }

    p = lexer->position;
    ch = (unsigned char)lexer->source[p];
    if (!ascii_is_digit(ch)) {
        return 0;
    }

    while (ascii_is_digit((unsigned char)lexer->source[p])) {
        p++;
    }

    ch = (unsigned char)lexer->source[p];
    return (ch == ' ' || ch == '\t' || ch == '\f' || ch == '\v' ||
            ch == ':' || ch == '\r' || ch == '\n' || ch == '\0');
}

static TOKEN scan_integer(LEXER *lexer, int is_line_number)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    unsigned long value;
    unsigned long limit;
    int digit;
    int overflow;
    TOKEN token;

    start = lexer->position;
    start_line = lexer->line;
    start_column = lexer->column;
    value = 0UL;
    overflow = 0;
    limit = is_line_number ? BASIC32_MAX_LINE_NUMBER :
                             BASIC32_MAX_INTEGER_VALUE;

    while (ascii_is_digit(current_char(lexer))) {
        digit = current_char(lexer) - '0';
        if (!overflow) {
            if (value > (limit - (unsigned long)digit) / 10UL) {
                overflow = 1;
            } else {
                value = value * 10UL + (unsigned long)digit;
            }
        }
        advance_char(lexer);
    }

    if (overflow) {
        return set_error(lexer, LEXER_ERROR_INTEGER_OVERFLOW,
                         start, start_line, start_column);
    }

    token = make_token(lexer,
                       is_line_number ? TOK_LINE_NUMBER :
                                        TOK_INTEGER_LITERAL,
                       start, start_line, start_column);
    token.integer = value;
    lexer->at_line_start = 0;
    lexer->line_has_tokens = 1;
    return token;
}

/* Scan a decimal literal. Its original spelling is retained in TOKEN.text;
 * conversion is deliberately deferred to the semantic/runtime layers. */
static TOKEN scan_float(LEXER *lexer)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    TOKEN token;
    int have_digit;

    start = lexer->position;
    start_line = lexer->line;
    start_column = lexer->column;
    have_digit = 0;

    while (ascii_is_digit(current_char(lexer))) {
        have_digit = 1;
        advance_char(lexer);
    }
    if (current_char(lexer) == '.') {
        advance_char(lexer);
        while (ascii_is_digit(current_char(lexer))) {
            have_digit = 1;
            advance_char(lexer);
        }
    }
    if (!have_digit || lexer->position == start ||
        lexer->source[start] == '.') {
        /* A leading-dot literal is handled by the caller; this branch is
         * retained as a defensive check for malformed scanner input. */
        return set_error(lexer, LEXER_ERROR_INVALID_CHARACTER,
                         start, start_line, start_column);
    }

    token = make_token(lexer, TOK_FLOAT_LITERAL, start,
                       start_line, start_column);
    lexer->at_line_start = 0;
    lexer->line_has_tokens = 1;
    return token;
}

static TOKEN scan_identifier(LEXER *lexer)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    unsigned long length;
    TOKEN_TYPE type;
    TOKEN token;

    start = lexer->position;
    start_line = lexer->line;
    start_column = lexer->column;

    while (ascii_is_alnum(current_char(lexer)) ||
           current_char(lexer) == '_') {
        advance_char(lexer);
    }

    if (current_char(lexer) == '$') {
        advance_char(lexer);
        if (ascii_is_alnum(current_char(lexer)) ||
            current_char(lexer) == '_' || current_char(lexer) == '$') {
            while (ascii_is_alnum(current_char(lexer)) ||
                   current_char(lexer) == '_' ||
                   current_char(lexer) == '$') {
                advance_char(lexer);
            }
            return set_error(lexer, LEXER_ERROR_INVALID_IDENTIFIER,
                             start, start_line, start_column);
        }
    }

    length = lexer->position - start;
    if (length > BASIC32_MAX_IDENTIFIER_LENGTH) {
        return set_error(lexer, LEXER_ERROR_IDENTIFIER_TOO_LONG,
                         start, start_line, start_column);
    }

    type = lookup_keyword(lexer->source + start, length);
    token = make_token(lexer, type, start, start_line, start_column);

    lexer->at_line_start = 0;
    lexer->line_has_tokens = 1;
    if (type == TOK_REM) {
        lexer->skip_to_eol = 1;
    }

    return token;
}

static TOKEN scan_string(LEXER *lexer)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    int ch;
    int closed;
    TOKEN token;

    start = lexer->position;
    start_line = lexer->line;
    start_column = lexer->column;
    closed = 0;

    advance_char(lexer); /* Opening quote. */

    while (current_char(lexer) != 0) {
        ch = current_char(lexer);

        if (ch == '\r' || ch == '\n') {
            break;
        }

        if (ch > 127 || (ch < 32 && ch != '\t')) {
            advance_char(lexer);
            return set_error(lexer,
                             LEXER_ERROR_INVALID_STRING_CHARACTER,
                             start, start_line, start_column);
        }

        if (ch == '"') {
            if (next_char(lexer) == '"') {
                advance_char(lexer);
                advance_char(lexer);
            } else {
                advance_char(lexer);
                closed = 1;
                break;
            }
        } else {
            advance_char(lexer);
        }
    }

    if (!closed) {
        return set_error(lexer, LEXER_ERROR_UNTERMINATED_STRING,
                         start, start_line, start_column);
    }

    token = make_token(lexer, TOK_STRING_LITERAL,
                       start, start_line, start_column);
    lexer->at_line_start = 0;
    lexer->line_has_tokens = 1;
    return token;
}

static TOKEN scan_punctuation(LEXER *lexer)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    int ch;
    TOKEN_TYPE type;

    start = lexer->position;
    start_line = lexer->line;
    start_column = lexer->column;
    ch = current_char(lexer);

    switch (ch) {
        case '+': type = TOK_PLUS; break;
        case '-': type = TOK_MINUS; break;
        case '*': type = TOK_MULTIPLY; break;
        case '/': type = TOK_DIVIDE; break;
        case '^': type = TOK_POWER; break;
        case '=': type = TOK_EQUAL; break;
        case '(': type = TOK_LEFT_PAREN; break;
        case ')': type = TOK_RIGHT_PAREN; break;
        case ',': type = TOK_COMMA; break;
        case ';': type = TOK_SEMICOLON; break;
        case ':': type = TOK_COLON; break;
        case '#': type = TOK_HASH; break;
        case '<':
            if (next_char(lexer) == '=') {
                advance_char(lexer);
                advance_char(lexer);
                type = TOK_LESS_EQUAL;
            } else if (next_char(lexer) == '>') {
                advance_char(lexer);
                advance_char(lexer);
                type = TOK_NOT_EQUAL;
            } else {
                advance_char(lexer);
                type = TOK_LESS;
            }
            break;
        case '>':
            if (next_char(lexer) == '=') {
                advance_char(lexer);
                advance_char(lexer);
                type = TOK_GREATER_EQUAL;
            } else {
                advance_char(lexer);
                type = TOK_GREATER;
            }
            break;
        default:
            advance_char(lexer);
            return set_error(lexer, LEXER_ERROR_INVALID_CHARACTER,
                             start, start_line, start_column);
    }

    if (ch != '<' && ch != '>') {
        advance_char(lexer);
    }

    lexer->at_line_start = 0;
    lexer->line_has_tokens = 1;
    return make_token(lexer, type, start, start_line, start_column);
}

void lexer_init(LEXER *lexer, const char *source)
{
    if (lexer == (LEXER *)0) {
        return;
    }

    lexer->source = (source != (const char *)0) ? source : "";
    lexer->position = 0UL;
    lexer->line = 1UL;
    lexer->column = 1UL;
    lexer->at_line_start = 1;
    lexer->line_has_tokens = 0;
    lexer->final_eol_emitted = 0;
    lexer->skip_to_eol = 0;
    lexer->error = LEXER_ERROR_NONE;
    lexer->error_line = 0UL;
    lexer->error_column = 0UL;
}

TOKEN lexer_next_token(LEXER *lexer)
{
    unsigned long start;
    unsigned long start_line;
    unsigned long start_column;
    int ch;
    TOKEN token;

    if (lexer == (LEXER *)0) {
        TOKEN invalid;
        invalid.type = TOK_ERROR;
        invalid.text = "";
        invalid.length = 0UL;
        invalid.offset = 0UL;
        invalid.integer = 0UL;
        invalid.line = 0UL;
        invalid.column = 0UL;
        return invalid;
    }

    if (lexer->error != LEXER_ERROR_NONE) {
        return make_empty_token(lexer, TOK_EOF);
    }

    for (;;) {
        if (lexer->skip_to_eol) {
            while (current_char(lexer) != 0 &&
                   current_char(lexer) != '\r' &&
                   current_char(lexer) != '\n') {
                advance_char(lexer);
            }
            lexer->skip_to_eol = 0;
        }

        skip_horizontal_space(lexer);
        ch = current_char(lexer);

        if (ch == '\r' || ch == '\n') {
            start = lexer->position;
            start_line = lexer->line;
            start_column = lexer->column;
            advance_newline(lexer);
            return make_token(lexer, TOK_EOL,
                              start, start_line, start_column);
        }

        if (ch == '\'') {
            while (current_char(lexer) != 0 &&
                   current_char(lexer) != '\r' &&
                   current_char(lexer) != '\n') {
                advance_char(lexer);
            }
            continue;
        }

        if (ch == 0) {
            if (lexer->line_has_tokens &&
                !lexer->final_eol_emitted) {
                lexer->final_eol_emitted = 1;
                lexer->line_has_tokens = 0;
                return make_empty_token(lexer, TOK_EOL);
            }
            return make_empty_token(lexer, TOK_EOF);
        }

        if (ch > 127) {
            start = lexer->position;
            start_line = lexer->line;
            start_column = lexer->column;
            advance_char(lexer);
            return set_error(lexer, LEXER_ERROR_INVALID_CHARACTER,
                             start, start_line, start_column);
        }

        if (is_line_number_candidate(lexer)) {
            return scan_integer(lexer, 1);
        }

        if (ascii_is_digit(ch)) {
            unsigned long p;

            p = lexer->position;
            while (ascii_is_digit((unsigned char)lexer->source[p])) {
                p++;
            }
            if (lexer->source[p] == '.') {
                return scan_float(lexer);
            }
            return scan_integer(lexer, 0);
        }

        if (ch == '.' && ascii_is_digit(next_char(lexer))) {
            start = lexer->position;
            start_line = lexer->line;
            start_column = lexer->column;
            advance_char(lexer);
            while (ascii_is_digit(current_char(lexer))) {
                advance_char(lexer);
            }
            token = make_token(lexer, TOK_FLOAT_LITERAL, start,
                               start_line, start_column);
            lexer->at_line_start = 0;
            lexer->line_has_tokens = 1;
            return token;
        }

        if (ascii_is_alpha(ch)) {
            return scan_identifier(lexer);
        }

        if (ch == '"') {
            return scan_string(lexer);
        }

        start = lexer->position;
        start_line = lexer->line;
        start_column = lexer->column;
        token = scan_punctuation(lexer);
        if (token.type == TOK_ERROR) {
            return token;
        }
        (void)start;
        (void)start_line;
        (void)start_column;
        return token;
    }
}

void lexer_destroy(LEXER *lexer)
{
    if (lexer == (LEXER *)0) {
        return;
    }

    lexer->source = (const char *)0;
    lexer->position = 0UL;
    lexer->line = 0UL;
    lexer->column = 0UL;
    lexer->at_line_start = 0;
    lexer->line_has_tokens = 0;
    lexer->final_eol_emitted = 0;
    lexer->skip_to_eol = 0;
    lexer->error = LEXER_ERROR_NONE;
    lexer->error_line = 0UL;
    lexer->error_column = 0UL;
}

const char *lexer_error_string(LEXER_ERROR error)
{
    switch (error) {
        case LEXER_ERROR_NONE:
            return "no error";
        case LEXER_ERROR_INVALID_CHARACTER:
            return "invalid character";
        case LEXER_ERROR_INTEGER_OVERFLOW:
            return "integer literal is outside the supported range";
        case LEXER_ERROR_IDENTIFIER_TOO_LONG:
            return "identifier exceeds 31 characters";
        case LEXER_ERROR_INVALID_IDENTIFIER:
            return "invalid identifier: '$' must be the final character";
        case LEXER_ERROR_UNTERMINATED_STRING:
            return "unterminated string literal";
        case LEXER_ERROR_INVALID_STRING_CHARACTER:
            return "string contains a character outside the supported ASCII text range";
        default:
            return "unknown lexer error";
    }
}

const char *lexer_token_name(TOKEN_TYPE type)
{
    switch (type) {
        case TOK_EOF: return "EOF";
        case TOK_EOL: return "EOL";
        case TOK_ERROR: return "ERROR";
        case TOK_LINE_NUMBER: return "LINE_NUMBER";
        case TOK_IDENTIFIER: return "IDENTIFIER";
        case TOK_INTEGER_LITERAL: return "INTEGER_LITERAL";
        case TOK_FLOAT_LITERAL: return "FLOAT_LITERAL";
        case TOK_STRING_LITERAL: return "STRING_LITERAL";
        case TOK_PRINT: return "PRINT";
        case TOK_INPUT: return "INPUT";
        case TOK_LINE: return "LINE";
        case TOK_LET: return "LET";
        case TOK_DIM: return "DIM";
        case TOK_AS: return "AS";
        case TOK_INTEGER: return "INTEGER";
        case TOK_DOUBLE: return "DOUBLE";
        case TOK_STRING: return "STRING";
        case TOK_GLOBAL: return "GLOBAL";
        case TOK_IF: return "IF";
        case TOK_THEN: return "THEN";
        case TOK_ELSE: return "ELSE";
        case TOK_END: return "END";
        case TOK_FOR: return "FOR";
        case TOK_TO: return "TO";
        case TOK_STEP: return "STEP";
        case TOK_NEXT: return "NEXT";
        case TOK_WHILE: return "WHILE";
        case TOK_WEND: return "WEND";
        case TOK_DO: return "DO";
        case TOK_LOOP: return "LOOP";
        case TOK_UNTIL: return "UNTIL";
        case TOK_EXIT: return "EXIT";
        case TOK_SUB: return "SUB";
        case TOK_FUNCTION: return "FUNCTION";
        case TOK_CALL: return "CALL";
        case TOK_GOTO: return "GOTO";
        case TOK_GOSUB: return "GOSUB";
        case TOK_RETURN: return "RETURN";
        case TOK_STOP: return "STOP";
        case TOK_REM: return "REM";
        case TOK_DATA: return "DATA";
        case TOK_READ: return "READ";
        case TOK_RESTORE: return "RESTORE";
        case TOK_CLS: return "CLS";
        case TOK_COLOR: return "COLOR";
        case TOK_LOCATE: return "LOCATE";
        case TOK_OPEN: return "OPEN";
        case TOK_CLOSE: return "CLOSE";
        case TOK_OUTPUT: return "OUTPUT";
        case TOK_APPEND: return "APPEND";
        case TOK_BINARY: return "BINARY";
        case TOK_EOF_FUNCTION: return "EOF_FUNCTION";
        case TOK_GET: return "GET";
        case TOK_PUT: return "PUT";
        case TOK_ON: return "ON";
        case TOK_ERROR_HANDLER: return "ERROR";
        case TOK_RESUME: return "RESUME";
        case TOK_RANDOMIZE: return "RANDOMIZE";
        case TOK_SELECT: return "SELECT";
        case TOK_CASE: return "CASE";
        case TOK_IS: return "IS";
        case TOK_OPTION: return "OPTION";
        case TOK_BASE: return "BASE";
        case TOK_AND: return "AND";
        case TOK_OR: return "OR";
        case TOK_NOT: return "NOT";
        case TOK_XOR: return "XOR";
        case TOK_MOD: return "MOD";
        case TOK_TRUE: return "TRUE";
        case TOK_FALSE: return "FALSE";
        case TOK_PLUS: return "PLUS";
        case TOK_MINUS: return "MINUS";
        case TOK_MULTIPLY: return "MULTIPLY";
        case TOK_DIVIDE: return "DIVIDE";
        case TOK_POWER: return "POWER";
        case TOK_EQUAL: return "EQUAL";
        case TOK_NOT_EQUAL: return "NOT_EQUAL";
        case TOK_LESS: return "LESS";
        case TOK_GREATER: return "GREATER";
        case TOK_LESS_EQUAL: return "LESS_EQUAL";
        case TOK_GREATER_EQUAL: return "GREATER_EQUAL";
        case TOK_LEFT_PAREN: return "LEFT_PAREN";
        case TOK_RIGHT_PAREN: return "RIGHT_PAREN";
        case TOK_COMMA: return "COMMA";
        case TOK_SEMICOLON: return "SEMICOLON";
        case TOK_COLON: return "COLON";
        case TOK_HASH: return "HASH";
        default: return "UNKNOWN_TOKEN";
    }
}
