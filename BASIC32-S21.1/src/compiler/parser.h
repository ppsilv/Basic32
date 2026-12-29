#ifndef BASIC32_PARSER_H
#define BASIC32_PARSER_H

#include "lexer.h"

/*
 * BASIC-32 parser public interface.
 * Compatible with ISO C89 / ANSI C.
 *
 * AST text fields are non-owning slices of the original source buffer.
 * The source buffer must remain valid while the AST is in use.
 */

typedef enum {
    AST_PROGRAM = 0,
    AST_BLOCK,
    AST_LABEL,
    AST_REM,

    AST_ASSIGN,
    AST_PRINT,
    AST_PRINT_ITEM,
    AST_INPUT,
    AST_LINE_INPUT,
    AST_DIM,
    AST_DIM_ITEM,
    AST_GLOBAL,

    AST_IF,
    AST_FOR,
    AST_WHILE,
    AST_DO,
    AST_EXIT,

    AST_CALL_STATEMENT,
    AST_GOTO,
    AST_GOSUB,
    AST_RETURN,
    AST_STOP,
    AST_END,

    AST_CLS,
    AST_COLOR,
    AST_LOCATE,
    AST_OPEN,
    AST_CLOSE,
    AST_GET,
    AST_PUT,

    AST_ON_ERROR_GOTO,
    AST_ON_BRANCH,
    AST_RANDOMIZE,
    AST_BRANCH_TARGET,
    AST_RESUME,

    AST_DATA,
    AST_READ,
    AST_RESTORE,

    AST_SUB_DECLARATION,
    AST_FUNCTION_DECLARATION,
    AST_PARAMETER,
    AST_SELECT,
    AST_CASE,

    AST_INTEGER_LITERAL,
    AST_FLOAT_LITERAL,
    AST_STRING_LITERAL,
    AST_BOOLEAN_LITERAL,
    AST_IDENTIFIER,
    AST_APPLY,
    AST_UNARY_EXPRESSION,
    AST_BINARY_EXPRESSION,
    AST_CASE_RANGE,
    AST_CASE_IS,
    AST_OPTION_BASE
} AST_NODE_TYPE;

#define AST_FLAG_ARRAY       1
#define AST_FLAG_FILE        2
#define AST_FLAG_PROMPT      4
#define AST_FLAG_CASE_ELSE   8
#define AST_FLAG_HAS_STEP    16
#define AST_FLAG_NEGATIVE    32
#define AST_FLAG_DISABLE_ERROR_HANDLER 64
#define AST_FLAG_TYPE_STRING 128
#define AST_FLAG_TYPE_DOUBLE 256

typedef enum {
    AST_SEPARATOR_NONE = 0,
    AST_SEPARATOR_COMMA,
    AST_SEPARATOR_SEMICOLON
} AST_SEPARATOR;

typedef struct AST_NODE AST_NODE;

struct AST_NODE {
    AST_NODE_TYPE type;
    TOKEN_TYPE operation;
    const char *text;
    unsigned long text_length;
    unsigned long number;
    unsigned long line;
    unsigned long column;
    int flags;
    AST_NODE *first_child;
    AST_NODE *last_child;
    AST_NODE *next;
};

typedef enum {
    PARSER_ERROR_NONE = 0,
    PARSER_ERROR_LEXER,
    PARSER_ERROR_UNEXPECTED_TOKEN,
    PARSER_ERROR_EXPECTED_TOKEN,
    PARSER_ERROR_INVALID_STATEMENT,
    PARSER_ERROR_MISSING_TERMINATOR,
    PARSER_ERROR_OUT_OF_MEMORY
} PARSER_ERROR;

typedef struct {
    LEXER lexer;
    TOKEN current;
    TOKEN lookahead;
    int failed;
    PARSER_ERROR error;
    unsigned long error_line;
    unsigned long error_column;
    TOKEN_TYPE expected_token;
    TOKEN_TYPE received_token;
    AST_NODE *program;
} PARSER;

void parser_init(PARSER *parser, const char *source);
int parser_parse(PARSER *parser, AST_NODE **program);
void parser_destroy(PARSER *parser);
void ast_destroy(AST_NODE *node);
const char *parser_error_string(PARSER_ERROR error);
const char *ast_node_type_name(AST_NODE_TYPE type);

#endif
