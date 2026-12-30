#include "parser.h"

#include "memory.h"

#include <string.h>

static void parser_advance(PARSER *parser);
static AST_NODE *parse_statement(PARSER *parser);
static AST_NODE *parse_expression(PARSER *parser);
static AST_NODE *parse_unary(PARSER *parser);
static AST_NODE *parse_statement_sequence(PARSER *parser, int inline_mode);

static void parser_fail(PARSER *parser, PARSER_ERROR error)
{
    if (parser == (PARSER *)0 || parser->failed) {
        return;
    }

    parser->failed = 1;
    parser->error = error;
    parser->error_line = parser->current.line;
    parser->error_column = parser->current.column;
    parser->received_token = parser->current.type;
}

static TOKEN parser_read_token(PARSER *parser)
{
    TOKEN token;

    token = lexer_next_token(&parser->lexer);
    if (token.type == TOK_ERROR && !parser->failed) {
        parser->failed = 1;
        parser->error = PARSER_ERROR_LEXER;
        parser->error_line = parser->lexer.error_line;
        parser->error_column = parser->lexer.error_column;
        parser->received_token = TOK_ERROR;
    }
    return token;
}

static void parser_advance(PARSER *parser)
{
    if (parser == (PARSER *)0 || parser->failed) {
        return;
    }

    parser->current = parser->lookahead;
    parser->lookahead = parser_read_token(parser);
}

static int parser_accept(PARSER *parser, TOKEN_TYPE type)
{
    if (!parser->failed && parser->current.type == type) {
        parser_advance(parser);
        return 1;
    }
    return 0;
}

static int parser_expect(PARSER *parser, TOKEN_TYPE type)
{
    if (parser->failed) {
        return 0;
    }
    if (parser->current.type != type) {
        parser->expected_token = type;
        parser->error_line = parser->current.line;
        parser->error_column = parser->current.column;
        parser->received_token = parser->current.type;
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        return 0;
    }
    parser_advance(parser);
    return !parser->failed;
}

static int parser_expect_terminator(PARSER *parser, TOKEN_TYPE type)
{
    if (parser->failed) {
        return 0;
    }
    if (parser->current.type != type) {
        parser->expected_token = type;
        parser_fail(parser, PARSER_ERROR_MISSING_TERMINATOR);
        return 0;
    }
    parser_advance(parser);
    return !parser->failed;
}

static int parser_expect_end_pair(PARSER *parser, TOKEN_TYPE second)
{
    if (parser->failed) {
        return 0;
    }
    if (parser->current.type != TOK_END ||
        parser->lookahead.type != second) {
        parser->expected_token = TOK_END;
        parser_fail(parser, PARSER_ERROR_MISSING_TERMINATOR);
        return 0;
    }
    parser_advance(parser);
    parser_advance(parser);
    return !parser->failed;
}

static AST_NODE *ast_new(PARSER *parser, AST_NODE_TYPE type,
                         const TOKEN *token)
{
    AST_NODE *node;

    node = (AST_NODE *)b32_memory_alloc((unsigned long)sizeof(AST_NODE));
    if (node == (AST_NODE *)0) {
        parser_fail(parser, PARSER_ERROR_OUT_OF_MEMORY);
        return (AST_NODE *)0;
    }

    memset(node, 0, sizeof(AST_NODE));
    node->type = type;
    if (token != (const TOKEN *)0) {
        node->text = token->text;
        node->text_length = token->length;
        node->number = token->integer;
        node->line = token->line;
        node->column = token->column;
    } else {
        node->line = parser->current.line;
        node->column = parser->current.column;
    }
    return node;
}

static void ast_append(AST_NODE *parent, AST_NODE *child)
{
    if (parent == (AST_NODE *)0 || child == (AST_NODE *)0) {
        return;
    }

    child->next = (AST_NODE *)0;
    if (parent->first_child == (AST_NODE *)0) {
        parent->first_child = child;
    } else {
        parent->last_child->next = child;
    }
    parent->last_child = child;
}

void ast_destroy(AST_NODE *node)
{
    AST_NODE *child;
    AST_NODE *next_child;
    AST_NODE *next_node;

    while (node != (AST_NODE *)0) {
        next_node = node->next;
        child = node->first_child;
        while (child != (AST_NODE *)0) {
            next_child = child->next;
            child->next = (AST_NODE *)0;
            ast_destroy(child);
            child = next_child;
        }
        b32_memory_free(node);
        node = next_node;
    }
}

static AST_NODE *new_from_current(PARSER *parser, AST_NODE_TYPE type)
{
    return ast_new(parser, type, &parser->current);
}


static int ascii_equal_identifier(const char *left, unsigned long left_length,
                                 const char *right, unsigned long right_length)
{
    unsigned long i;
    int a;
    int b;

    if (left_length != right_length) {
        return 0;
    }
    for (i = 0UL; i < left_length; i++) {
        a = (unsigned char)left[i];
        b = (unsigned char)right[i];
        if (a >= 'a' && a <= 'z') {
            a -= ('a' - 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b -= ('a' - 'A');
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

static int is_type_token(TOKEN_TYPE type)
{
    return type == TOK_INTEGER || type == TOK_DOUBLE ||
           type == TOK_STRING;
}

static int is_block_terminator(const PARSER *parser)
{
    TOKEN_TYPE next_type;

    if (parser->current.type == TOK_ELSE ||
        parser->current.type == TOK_CASE ||
        parser->current.type == TOK_WEND ||
        parser->current.type == TOK_NEXT ||
        parser->current.type == TOK_LOOP) {
        return 1;
    }

    if (parser->current.type == TOK_END) {
        next_type = parser->lookahead.type;
        if (next_type == TOK_IF || next_type == TOK_SUB ||
            next_type == TOK_FUNCTION || next_type == TOK_SELECT) {
            return 1;
        }
    }
    return 0;
}

static int is_line_boundary(const PARSER *parser, int inline_mode)
{
    if (parser->current.type == TOK_EOL ||
        parser->current.type == TOK_EOF) {
        return 1;
    }
    if (inline_mode && parser->current.type == TOK_ELSE) {
        return 1;
    }
    return 0;
}

static AST_NODE *parse_lvalue(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *index;
    TOKEN name;

    if (parser->current.type != TOK_IDENTIFIER) {
        parser_fail(parser, PARSER_ERROR_INVALID_STATEMENT);
        return (AST_NODE *)0;
    }

    name = parser->current;
    parser_advance(parser);
    if (parser->failed) {
        return (AST_NODE *)0;
    }

    if (parser_accept(parser, TOK_LEFT_PAREN)) {
        node = ast_new(parser, AST_APPLY, &name);
        if (node == (AST_NODE *)0) {
            return (AST_NODE *)0;
        }
        if (parser->current.type == TOK_RIGHT_PAREN) {
            parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        index = parse_expression(parser);
        if (index == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, index);
        if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        return node;
    }

    return ast_new(parser, AST_IDENTIFIER, &name);
}

static AST_NODE *parse_primary(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *argument;
    TOKEN token;

    token = parser->current;
    switch (token.type) {
        case TOK_INTEGER_LITERAL:
            node = ast_new(parser, AST_INTEGER_LITERAL, &token);
            parser_advance(parser);
            return node;

        case TOK_FLOAT_LITERAL:
            node = ast_new(parser, AST_FLOAT_LITERAL, &token);
            parser_advance(parser);
            return node;

        case TOK_STRING_LITERAL:
            node = ast_new(parser, AST_STRING_LITERAL, &token);
            parser_advance(parser);
            return node;

        case TOK_TRUE:
        case TOK_FALSE:
            node = ast_new(parser, AST_BOOLEAN_LITERAL, &token);
            if (node != (AST_NODE *)0) {
                node->number = (token.type == TOK_TRUE) ? (unsigned long)(-1L) : 0UL;
                node->operation = token.type;
            }
            parser_advance(parser);
            return node;

        case TOK_EOF_FUNCTION:
        case TOK_IDENTIFIER:
            parser_advance(parser);
            if (parser->failed) {
                return (AST_NODE *)0;
            }
            if (parser_accept(parser, TOK_LEFT_PAREN)) {
                node = ast_new(parser, AST_APPLY, &token);
                if (node == (AST_NODE *)0) {
                    return (AST_NODE *)0;
                }
                if (parser->current.type != TOK_RIGHT_PAREN) {
                    for (;;) {
                        argument = parse_expression(parser);
                        if (argument == (AST_NODE *)0) {
                            ast_destroy(node);
                            return (AST_NODE *)0;
                        }
                        ast_append(node, argument);
                        if (!parser_accept(parser, TOK_COMMA)) {
                            break;
                        }
                    }
                }
                if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
                    ast_destroy(node);
                    return (AST_NODE *)0;
                }
                return node;
            }
            if (token.type == TOK_EOF_FUNCTION) {
                parser->expected_token = TOK_LEFT_PAREN;
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                return (AST_NODE *)0;
            }
            return ast_new(parser, AST_IDENTIFIER, &token);

        case TOK_LEFT_PAREN:
            parser_advance(parser);
            node = parse_expression(parser);
            if (node == (AST_NODE *)0) {
                return (AST_NODE *)0;
            }
            if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            return node;

        default:
            parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
            return (AST_NODE *)0;
    }
}

static AST_NODE *make_unary(PARSER *parser, TOKEN_TYPE operation,
                            const TOKEN *token, AST_NODE *operand)
{
    AST_NODE *node;

    node = ast_new(parser, AST_UNARY_EXPRESSION, token);
    if (node == (AST_NODE *)0) {
        ast_destroy(operand);
        return (AST_NODE *)0;
    }
    node->operation = operation;
    ast_append(node, operand);
    return node;
}

static AST_NODE *make_binary(PARSER *parser, TOKEN_TYPE operation,
                             const TOKEN *token,
                             AST_NODE *left, AST_NODE *right)
{
    AST_NODE *node;

    node = ast_new(parser, AST_BINARY_EXPRESSION, token);
    if (node == (AST_NODE *)0) {
        ast_destroy(left);
        ast_destroy(right);
        return (AST_NODE *)0;
    }
    node->operation = operation;
    ast_append(node, left);
    ast_append(node, right);
    return node;
}

static AST_NODE *parse_power(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_primary(parser);
    if (left == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }

    if (parser->current.type == TOK_POWER) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_unary(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        return make_binary(parser, TOK_POWER, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_unary(PARSER *parser)
{
    TOKEN operation;
    AST_NODE *operand;

    if (parser->current.type == TOK_PLUS ||
        parser->current.type == TOK_MINUS ||
        parser->current.type == TOK_NOT) {
        operation = parser->current;
        parser_advance(parser);
        operand = parse_unary(parser);
        if (operand == (AST_NODE *)0) {
            return (AST_NODE *)0;
        }
        return make_unary(parser, operation.type, &operation, operand);
    }
    return parse_power(parser);
}

static AST_NODE *parse_multiplicative(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_unary(parser);
    while (left != (AST_NODE *)0 &&
           (parser->current.type == TOK_MULTIPLY ||
            parser->current.type == TOK_DIVIDE ||
            parser->current.type == TOK_MOD)) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_unary(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, operation.type, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_additive(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_multiplicative(parser);
    while (left != (AST_NODE *)0 &&
           (parser->current.type == TOK_PLUS ||
            parser->current.type == TOK_MINUS)) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_multiplicative(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, operation.type, &operation, left, right);
    }
    return left;
}

static int is_relational_operator(TOKEN_TYPE type)
{
    return type == TOK_EQUAL || type == TOK_NOT_EQUAL ||
           type == TOK_LESS || type == TOK_GREATER ||
           type == TOK_LESS_EQUAL || type == TOK_GREATER_EQUAL;
}

static AST_NODE *parse_relational(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_additive(parser);
    if (left == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }

    if (is_relational_operator(parser->current.type)) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_additive(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, operation.type, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_not(PARSER *parser)
{
    TOKEN operation;
    AST_NODE *operand;

    if (parser->current.type == TOK_NOT) {
        operation = parser->current;
        parser_advance(parser);
        operand = parse_not(parser);
        if (operand == (AST_NODE *)0) {
            return (AST_NODE *)0;
        }
        return make_unary(parser, TOK_NOT, &operation, operand);
    }
    return parse_relational(parser);
}

static AST_NODE *parse_and(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_not(parser);
    while (left != (AST_NODE *)0 && parser->current.type == TOK_AND) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_not(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, TOK_AND, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_xor(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_and(parser);
    while (left != (AST_NODE *)0 && parser->current.type == TOK_XOR) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_and(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, TOK_XOR, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_or(PARSER *parser)
{
    AST_NODE *left;
    AST_NODE *right;
    TOKEN operation;

    left = parse_xor(parser);
    while (left != (AST_NODE *)0 && parser->current.type == TOK_OR) {
        operation = parser->current;
        parser_advance(parser);
        right = parse_xor(parser);
        if (right == (AST_NODE *)0) {
            ast_destroy(left);
            return (AST_NODE *)0;
        }
        left = make_binary(parser, TOK_OR, &operation, left, right);
    }
    return left;
}

static AST_NODE *parse_expression(PARSER *parser)
{
    return parse_or(parser);
}

static int parse_branch_target(PARSER *parser, AST_NODE *node)
{
    TOKEN token;

    token = parser->current;
    if (token.type == TOK_INTEGER_LITERAL ||
        token.type == TOK_LINE_NUMBER) {
        node->number = token.integer;
        node->operation = token.type;
        node->text = token.text;
        node->text_length = token.length;
        node->line = token.line;
        node->column = token.column;
        parser_advance(parser);
        return !parser->failed;
    }
    if (token.type == TOK_IDENTIFIER) {
        node->text = token.text;
        node->text_length = token.length;
        node->operation = TOK_IDENTIFIER;
        parser_advance(parser);
        return !parser->failed;
    }
    parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
    return 0;
}

static int parse_file_channel(PARSER *parser, AST_NODE *node)
{
    TOKEN token;

    if (!parser_expect(parser, TOK_HASH)) {
        return 0;
    }
    if (parser->current.type != TOK_INTEGER_LITERAL) {
        parser->expected_token = TOK_INTEGER_LITERAL;
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        return 0;
    }
    token = parser->current;
    node->number = token.integer;
    parser_advance(parser);
    return !parser->failed;
}

static AST_NODE *parse_print(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *item;
    AST_NODE *expression;
    TOKEN start;
    TOKEN separator;

    start = parser->current;
    node = ast_new(parser, AST_PRINT, &start);
    parser_advance(parser);
    if (node == (AST_NODE *)0 || parser->failed) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }

    if (parser_accept(parser, TOK_HASH)) {
        if (parser->current.type != TOK_INTEGER_LITERAL) {
            parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        node->number = parser->current.integer;
        node->flags |= AST_FLAG_FILE;
        parser_advance(parser);
        if (!parser_expect(parser, TOK_COMMA)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    }

    while (!parser->failed && !is_line_boundary(parser, 1) &&
           parser->current.type != TOK_COLON) {
        expression = parse_expression(parser);
        if (expression == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        item = ast_new(parser, AST_PRINT_ITEM, (const TOKEN *)0);
        if (item == (AST_NODE *)0) {
            ast_destroy(expression);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(item, expression);

        if (parser->current.type == TOK_COMMA ||
            parser->current.type == TOK_SEMICOLON) {
            separator = parser->current;
            item->flags = (separator.type == TOK_COMMA) ?
                          AST_SEPARATOR_COMMA : AST_SEPARATOR_SEMICOLON;
            parser_advance(parser);
        }
        ast_append(node, item);
        if (item->flags == AST_SEPARATOR_NONE) {
            break;
        }
    }
    return node;
}

static AST_NODE *parse_input(PARSER *parser, int line_input)
{
    AST_NODE *node;
    AST_NODE *target;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, line_input ? AST_LINE_INPUT : AST_INPUT, &start);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }

    if (line_input) {
        parser_advance(parser); /* LINE */
        if (!parser_expect(parser, TOK_INPUT)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    } else {
        parser_advance(parser); /* INPUT */
    }

    if (parser_accept(parser, TOK_HASH)) {
        if (parser->current.type != TOK_INTEGER_LITERAL) {
            parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        node->number = parser->current.integer;
        node->flags |= AST_FLAG_FILE;
        parser_advance(parser);
        if (!parser_expect(parser, TOK_COMMA)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    } else if (parser->current.type == TOK_STRING_LITERAL) {
        node->text = parser->current.text;
        node->text_length = parser->current.length;
        node->flags |= AST_FLAG_PROMPT;
        parser_advance(parser);
        if (!parser_expect(parser, TOK_SEMICOLON)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    }

    target = parse_lvalue(parser);
    if (target == (AST_NODE *)0) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, target);

    if (!line_input) {
        while (parser_accept(parser, TOK_COMMA)) {
            target = parse_lvalue(parser);
            if (target == (AST_NODE *)0) {
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            ast_append(node, target);
        }
    }
    return node;
}

static AST_NODE *parse_assignment(PARSER *parser, int with_let)
{
    AST_NODE *node;
    AST_NODE *left;
    AST_NODE *right;
    TOKEN start;

    start = parser->current;
    if (with_let) {
        parser_advance(parser);
    }
    node = ast_new(parser, AST_ASSIGN, &start);
    left = parse_lvalue(parser);
    if (left == (AST_NODE *)0) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (!parser_expect(parser, TOK_EQUAL)) {
        ast_destroy(left);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    right = parse_expression(parser);
    if (right == (AST_NODE *)0) {
        ast_destroy(left);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (node == (AST_NODE *)0) {
        ast_destroy(left);
        ast_destroy(right);
        return (AST_NODE *)0;
    }
    ast_append(node, left);
    ast_append(node, right);
    return node;
}

static AST_NODE *parse_dim(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *item;
    AST_NODE *bound;
    TOKEN start;
    TOKEN name;

    start = parser->current;
    node = ast_new(parser, AST_DIM, &start);
    parser_advance(parser);

    while (!parser->failed) {
        if (parser->current.type != TOK_IDENTIFIER) {
            parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        name = parser->current;
        parser_advance(parser);
        item = ast_new(parser, AST_DIM_ITEM, &name);
        if (item == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }

        if (parser_accept(parser, TOK_LEFT_PAREN)) {
            item->flags |= AST_FLAG_ARRAY;
            bound = parse_expression(parser);
            if (bound == (AST_NODE *)0) {
                ast_destroy(item);
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            ast_append(item, bound);
            if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
                ast_destroy(item);
                ast_destroy(node);
                return (AST_NODE *)0;
            }
        }

        if (parser_accept(parser, TOK_AS)) {
            if (!is_type_token(parser->current.type)) {
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                ast_destroy(item);
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            item->operation = parser->current.type;
            parser_advance(parser);
        }
        ast_append(node, item);
        if (!parser_accept(parser, TOK_COMMA)) {
            break;
        }
    }
    return node;
}

static AST_NODE *parse_global(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *name_node;
    TOKEN start;
    TOKEN name;

    start = parser->current;
    node = ast_new(parser, AST_GLOBAL, &start);
    parser_advance(parser);
    while (!parser->failed) {
        if (parser->current.type != TOK_IDENTIFIER) {
            parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        name = parser->current;
        name_node = ast_new(parser, AST_IDENTIFIER, &name);
        parser_advance(parser);
        ast_append(node, name_node);
        if (!parser_accept(parser, TOK_COMMA)) {
            break;
        }
    }
    return node;
}

static AST_NODE *parse_if(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *condition;
    AST_NODE *then_block;
    AST_NODE *else_block;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_IF, &start);
    parser_advance(parser);
    condition = parse_expression(parser);
    if (condition == (AST_NODE *)0 || !parser_expect(parser, TOK_THEN)) {
        ast_destroy(condition);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, condition);

    if (parser_accept(parser, TOK_EOL)) {
        then_block = parse_statement_sequence(parser, 0);
        if (then_block == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, then_block);

        if (parser_accept(parser, TOK_ELSE)) {
            if (!parser_expect(parser, TOK_EOL)) {
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            else_block = parse_statement_sequence(parser, 0);
            if (else_block == (AST_NODE *)0) {
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            ast_append(node, else_block);
        }

        if (!parser_expect_end_pair(parser, TOK_IF)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    } else {
        then_block = parse_statement_sequence(parser, 1);
        if (then_block == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, then_block);
        if (parser_accept(parser, TOK_ELSE)) {
            else_block = parse_statement_sequence(parser, 1);
            if (else_block == (AST_NODE *)0) {
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            ast_append(node, else_block);
        }
    }
    return node;
}

static AST_NODE *parse_for(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *start_expr;
    AST_NODE *end_expr;
    AST_NODE *step_expr;
    AST_NODE *body;
    TOKEN start;
    TOKEN variable;
    TOKEN next_name;

    start = parser->current;
    parser_advance(parser);
    if (parser->current.type != TOK_IDENTIFIER) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        return (AST_NODE *)0;
    }
    variable = parser->current;
    parser_advance(parser);
    node = ast_new(parser, AST_FOR, &start);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    node->text = variable.text;
    node->text_length = variable.length;
    if (!parser_expect(parser, TOK_EQUAL)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    start_expr = parse_expression(parser);
    if (start_expr == (AST_NODE *)0 || !parser_expect(parser, TOK_TO)) {
        ast_destroy(start_expr);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    end_expr = parse_expression(parser);
    if (end_expr == (AST_NODE *)0) {
        ast_destroy(start_expr);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, start_expr);
    ast_append(node, end_expr);

    if (parser_accept(parser, TOK_STEP)) {
        step_expr = parse_expression(parser);
        if (step_expr == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        node->flags |= AST_FLAG_HAS_STEP;
        ast_append(node, step_expr);
    }
    if (!parser_expect(parser, TOK_EOL)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    body = parse_statement_sequence(parser, 0);
    if (body == (AST_NODE *)0) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, body);
    if (!parser_expect(parser, TOK_NEXT)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (parser->current.type == TOK_IDENTIFIER) {
        next_name = parser->current;
        if (!ascii_equal_identifier(next_name.text, next_name.length,
                                    variable.text, variable.length)) {
            parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        parser_advance(parser);
    }
    return node;
}

static AST_NODE *parse_while(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *condition;
    AST_NODE *body;
    TOKEN start;

    start = parser->current;
    parser_advance(parser);
    node = ast_new(parser, AST_WHILE, &start);
    condition = parse_expression(parser);
    if (node == (AST_NODE *)0 || condition == (AST_NODE *)0 ||
        !parser_expect(parser, TOK_EOL)) {
        ast_destroy(condition);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, condition);
    body = parse_statement_sequence(parser, 0);
    if (body == (AST_NODE *)0 || !parser_expect_terminator(parser, TOK_WEND)) {
        ast_destroy(body);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, body);
    return node;
}

static AST_NODE *parse_do(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *body;
    AST_NODE *condition;
    TOKEN start;

    start = parser->current;
    parser_advance(parser);
    node = ast_new(parser, AST_DO, &start);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    /* condicao no inicio: number guarda TOK_WHILE/TOK_UNTIL (0 = nenhuma) */
    node->number = 0UL;
    if (parser->current.type == TOK_UNTIL ||
        parser->current.type == TOK_WHILE) {
        node->number = (unsigned long)parser->current.type;
        parser_advance(parser);
        condition = parse_expression(parser);
        if (condition == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, condition);
    }
    if (!parser_expect(parser, TOK_EOL)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    body = parse_statement_sequence(parser, 0);
    if (body == (AST_NODE *)0 || !parser_expect_terminator(parser, TOK_LOOP)) {
        ast_destroy(body);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, body);
    if (parser->current.type == TOK_UNTIL ||
        parser->current.type == TOK_WHILE) {
        node->operation = parser->current.type;
        parser_advance(parser);
        condition = parse_expression(parser);
        if (condition == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, condition);
    }
    return node;
}

static AST_NODE *parse_call_statement(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *argument;
    TOKEN start;
    TOKEN name;

    start = parser->current;
    parser_advance(parser);
    if (parser->current.type != TOK_IDENTIFIER) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        return (AST_NODE *)0;
    }
    name = parser->current;
    parser_advance(parser);
    node = ast_new(parser, AST_CALL_STATEMENT, &start);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    node->text = name.text;
    node->text_length = name.length;
    if (parser_accept(parser, TOK_LEFT_PAREN)) {
        if (parser->current.type != TOK_RIGHT_PAREN) {
            for (;;) {
                argument = parse_expression(parser);
                if (argument == (AST_NODE *)0) {
                    ast_destroy(node);
                    return (AST_NODE *)0;
                }
                ast_append(node, argument);
                if (!parser_accept(parser, TOK_COMMA)) {
                    break;
                }
            }
        }
        if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    }
    return node;
}

static AST_NODE *parse_branch_statement(PARSER *parser,
                                        AST_NODE_TYPE type)
{
    AST_NODE *node;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, type, &start);
    parser_advance(parser);
    if (node == (AST_NODE *)0 || !parse_branch_target(parser, node)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    return node;
}

static AST_NODE *parse_data(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *value;
    TOKEN start;
    TOKEN literal;

    start = parser->current;
    node = ast_new(parser, AST_DATA, &start);
    parser_advance(parser);
    while (!parser->failed && !is_line_boundary(parser, 1) &&
           parser->current.type != TOK_COLON) {
        if (parser->current.type == TOK_MINUS) {
            literal = parser->current;
            parser_advance(parser);
            if (parser->current.type != TOK_INTEGER_LITERAL &&
                parser->current.type != TOK_FLOAT_LITERAL) {
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            value = ast_new(parser,
                (parser->current.type == TOK_FLOAT_LITERAL) ?
                AST_FLOAT_LITERAL : AST_INTEGER_LITERAL, &parser->current);
            if (value != (AST_NODE *)0) {
                value->flags = AST_FLAG_NEGATIVE;
                value->operation = TOK_MINUS;
            }
            parser_advance(parser);
            (void)literal;
        } else if (parser->current.type == TOK_INTEGER_LITERAL) {
            value = ast_new(parser, AST_INTEGER_LITERAL, &parser->current);
            parser_advance(parser);
        } else if (parser->current.type == TOK_FLOAT_LITERAL) {
            value = ast_new(parser, AST_FLOAT_LITERAL, &parser->current);
            parser_advance(parser);
        } else if (parser->current.type == TOK_STRING_LITERAL) {
            value = ast_new(parser, AST_STRING_LITERAL, &parser->current);
            parser_advance(parser);
        } else {
            parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        if (value == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, value);
        if (!parser_accept(parser, TOK_COMMA)) {
            break;
        }
    }
    return node;
}

static AST_NODE *parse_read(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *target;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_READ, &start);
    parser_advance(parser);
    do {
        target = parse_lvalue(parser);
        if (target == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, target);
    } while (parser_accept(parser, TOK_COMMA));
    return node;
}

static AST_NODE *parse_simple_control(PARSER *parser, AST_NODE_TYPE type)
{
    AST_NODE *node;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, type, &start);
    parser_advance(parser);
    return node;
}

static AST_NODE *parse_color(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *foreground;
    AST_NODE *background;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_COLOR, &start);
    parser_advance(parser);
    foreground = parse_expression(parser);
    if (foreground == (AST_NODE *)0 ||
        !parser_expect(parser, TOK_COMMA)) {
        ast_destroy(foreground);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    background = parse_expression(parser);
    if (background == (AST_NODE *)0) {
        ast_destroy(foreground);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, foreground);
    ast_append(node, background);
    return node;
}

static AST_NODE *parse_locate(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *row;
    AST_NODE *column;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_LOCATE, &start);
    parser_advance(parser);
    row = parse_expression(parser);
    if (row == (AST_NODE *)0 || !parser_expect(parser, TOK_COMMA)) {
        ast_destroy(row);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    column = parse_expression(parser);
    if (column == (AST_NODE *)0) {
        ast_destroy(row);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, row);
    ast_append(node, column);
    return node;
}

static AST_NODE *parse_open(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *filename;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_OPEN, &start);
    parser_advance(parser);
    filename = parse_expression(parser);
    if (filename == (AST_NODE *)0 || !parser_expect(parser, TOK_FOR)) {
        ast_destroy(filename);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, filename);
    if (parser->current.type != TOK_INPUT &&
        parser->current.type != TOK_OUTPUT &&
        parser->current.type != TOK_APPEND &&
        parser->current.type != TOK_BINARY) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    node->operation = parser->current.type;
    parser_advance(parser);
    if (!parser_expect(parser, TOK_AS) ||
        !parse_file_channel(parser, node)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    return node;
}

static AST_NODE *parse_close(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *channel;
    TOKEN start;
    TOKEN number;

    start = parser->current;
    node = ast_new(parser, AST_CLOSE, &start);
    parser_advance(parser);
    if (parser->current.type == TOK_EOL || parser->current.type == TOK_EOF) {
        return node;
    }
    do {
        if (!parser_expect(parser, TOK_HASH) ||
            parser->current.type != TOK_INTEGER_LITERAL) {
            if (!parser->failed) {
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            }
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        number = parser->current;
        channel = ast_new(parser, AST_INTEGER_LITERAL, &number);
        parser_advance(parser);
        ast_append(node, channel);
    } while (parser_accept(parser, TOK_COMMA));
    return node;
}

static AST_NODE *parse_get_put(PARSER *parser, int is_get)
{
    AST_NODE *node;
    AST_NODE *position;
    AST_NODE *value;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, is_get ? AST_GET : AST_PUT, &start);
    parser_advance(parser);
    if (node == (AST_NODE *)0 || !parse_file_channel(parser, node) ||
        !parser_expect(parser, TOK_COMMA)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    position = parse_expression(parser);
    if (position == (AST_NODE *)0 || !parser_expect(parser, TOK_COMMA)) {
        ast_destroy(position);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (is_get) {
        value = parse_lvalue(parser);
    } else {
        value = parse_expression(parser);
    }
    if (value == (AST_NODE *)0) {
        ast_destroy(position);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, position);
    ast_append(node, value);
    return node;
}

static AST_NODE *parse_on_branch(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *selector;
    AST_NODE *target;
    TOKEN start;
    TOKEN target_start;

    start = parser->current;
    node = ast_new(parser, AST_ON_BRANCH, &start);
    parser_advance(parser);
    selector = parse_expression(parser);
    if (node == (AST_NODE *)0 || selector == (AST_NODE *)0) {
        ast_destroy(selector);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (parser->current.type != TOK_GOTO &&
        parser->current.type != TOK_GOSUB) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        ast_destroy(selector);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    node->operation = parser->current.type;
    parser_advance(parser);
    ast_append(node, selector);

    for (;;) {
        target_start = parser->current;
        target = ast_new(parser, AST_BRANCH_TARGET, &target_start);
        if (target == (AST_NODE *)0 ||
            !parse_branch_target(parser, target)) {
            ast_destroy(target);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, target);
        if (!parser_accept(parser, TOK_COMMA)) {
            break;
        }
    }
    return node;
}

static AST_NODE *parse_randomize(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *seed;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_RANDOMIZE, &start);
    parser_advance(parser);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    if (parser->current.type != TOK_EOL &&
        parser->current.type != TOK_EOF &&
        parser->current.type != TOK_COLON) {
        seed = parse_expression(parser);
        if (seed == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(node, seed);
    }
    return node;
}

static AST_NODE *parse_on_error(PARSER *parser)
{
    AST_NODE *node;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_ON_ERROR_GOTO, &start);
    parser_advance(parser);
    if (!parser_expect(parser, TOK_ERROR_HANDLER) ||
        !parser_expect(parser, TOK_GOTO)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    /* ON ERROR GOTO 0 disables the current handler. */
    if (parser->current.type == TOK_INTEGER_LITERAL &&
        parser->current.integer == 0UL) {
        node->flags |= AST_FLAG_DISABLE_ERROR_HANDLER;
        parser_advance(parser);
        return node;
    }
    if (!parse_branch_target(parser, node)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    return node;
}

static AST_NODE *parse_resume(PARSER *parser)
{
    AST_NODE *node;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_RESUME, &start);
    if (node != (AST_NODE *)0) {
        node->text = (const char *)0;
        node->text_length = 0UL;
        node->number = 0UL;
        node->operation = (TOKEN_TYPE)0;
    }
    parser_advance(parser);
    if (parser_accept(parser, TOK_NEXT)) {
        node->operation = TOK_NEXT;
    } else if (parser->current.type == TOK_IDENTIFIER ||
               parser->current.type == TOK_INTEGER_LITERAL) {
        if (!parse_branch_target(parser, node)) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
    }
    return node;
}

static AST_NODE *parse_parameter_list(PARSER *parser, AST_NODE *declaration,
                                      unsigned long *count)
{
    AST_NODE *parameter;
    TOKEN name;

    *count = 0UL;
    if (!parser_accept(parser, TOK_LEFT_PAREN)) {
        return declaration;
    }
    if (parser->current.type != TOK_RIGHT_PAREN) {
        for (;;) {
            if (parser->current.type != TOK_IDENTIFIER) {
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                ast_destroy(declaration);
                return (AST_NODE *)0;
            }
            name = parser->current;
            parser_advance(parser);
            parameter = ast_new(parser, AST_PARAMETER, &name);
            if (parameter == (AST_NODE *)0) {
                ast_destroy(declaration);
                return (AST_NODE *)0;
            }
            if (parser_accept(parser, TOK_LEFT_PAREN)) {
                if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
                    ast_destroy(parameter);
                    ast_destroy(declaration);
                    return (AST_NODE *)0;
                }
                parameter->flags |= AST_FLAG_ARRAY;
            }
            if (parser_accept(parser, TOK_AS)) {
                if (!is_type_token(parser->current.type)) {
                    parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                    ast_destroy(parameter);
                    ast_destroy(declaration);
                    return (AST_NODE *)0;
                }
                parameter->operation = parser->current.type;
                parser_advance(parser);
            }
            ast_append(declaration, parameter);
            (*count)++;
            if (!parser_accept(parser, TOK_COMMA)) {
                break;
            }
        }
    }
    if (!parser_expect(parser, TOK_RIGHT_PAREN)) {
        ast_destroy(declaration);
        return (AST_NODE *)0;
    }
    return declaration;
}

static AST_NODE *parse_sub_function(PARSER *parser, int is_function)
{
    AST_NODE *node;
    AST_NODE *body;
    TOKEN start;
    TOKEN name;
    unsigned long parameter_count;

    start = parser->current;
    parser_advance(parser);
    if (parser->current.type != TOK_IDENTIFIER) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        return (AST_NODE *)0;
    }
    name = parser->current;
    parser_advance(parser);
    node = ast_new(parser,
                   is_function ? AST_FUNCTION_DECLARATION : AST_SUB_DECLARATION,
                   &start);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    node->text = name.text;
    node->text_length = name.length;
    node = parse_parameter_list(parser, node, &parameter_count);
    if (node == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    node->number = parameter_count;

    if (is_function && parser_accept(parser, TOK_AS)) {
        if (!is_type_token(parser->current.type)) {
            parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        node->operation = parser->current.type;
        parser_advance(parser);
    }
    if (!parser_expect(parser, TOK_EOL)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    body = parse_statement_sequence(parser, 0);
    if (body == (AST_NODE *)0 ||
        !parser_expect_end_pair(parser,
                                is_function ? TOK_FUNCTION : TOK_SUB)) {
        ast_destroy(body);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, body);
    return node;
}

static AST_NODE *parse_select(PARSER *parser)
{
    AST_NODE *node;
    AST_NODE *selector;
    AST_NODE *case_node;
    AST_NODE *case_expr;
    AST_NODE *case_item;
    AST_NODE *case_body;
    TOKEN start;
    TOKEN operation;

    start = parser->current;
    node = ast_new(parser, AST_SELECT, &start);
    parser_advance(parser);
    if (!parser_expect(parser, TOK_CASE)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    selector = parse_expression(parser);
    if (selector == (AST_NODE *)0 || !parser_expect(parser, TOK_EOL)) {
        ast_destroy(selector);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    ast_append(node, selector);

    while (!parser->failed && parser->current.type == TOK_CASE) {
        case_node = ast_new(parser, AST_CASE, &parser->current);
        if (case_node == (AST_NODE *)0) {
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        parser_advance(parser);
        if (parser_accept(parser, TOK_ELSE)) {
            case_node->flags |= AST_FLAG_CASE_ELSE;
        } else {
            for (;;) {
                if (parser_accept(parser, TOK_IS)) {
                    operation = parser->current;
                    if (!is_relational_operator(operation.type)) {
                        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                        ast_destroy(case_node);
                        ast_destroy(node);
                        return (AST_NODE *)0;
                    }
                    parser_advance(parser);
                    case_item = ast_new(parser, AST_CASE_IS, &operation);
                    case_expr = parse_expression(parser);
                    if (case_item == (AST_NODE *)0 ||
                        case_expr == (AST_NODE *)0) {
                        ast_destroy(case_item);
                        ast_destroy(case_expr);
                        ast_destroy(case_node);
                        ast_destroy(node);
                        return (AST_NODE *)0;
                    }
                    case_item->operation = operation.type;
                    ast_append(case_item, case_expr);
                    ast_append(case_node, case_item);
                } else {
                    case_expr = parse_expression(parser);
                    if (case_expr == (AST_NODE *)0) {
                        ast_destroy(case_node);
                        ast_destroy(node);
                        return (AST_NODE *)0;
                    }
                    if (parser_accept(parser, TOK_TO)) {
                        case_item = ast_new(parser, AST_CASE_RANGE,
                                            (const TOKEN *)0);
                        if (case_item == (AST_NODE *)0) {
                            ast_destroy(case_expr);
                            ast_destroy(case_node);
                            ast_destroy(node);
                            return (AST_NODE *)0;
                        }
                        ast_append(case_item, case_expr);
                        case_expr = parse_expression(parser);
                        if (case_expr == (AST_NODE *)0) {
                            ast_destroy(case_item);
                            ast_destroy(case_node);
                            ast_destroy(node);
                            return (AST_NODE *)0;
                        }
                        ast_append(case_item, case_expr);
                        ast_append(case_node, case_item);
                    } else {
                        ast_append(case_node, case_expr);
                    }
                }
                if (!parser_accept(parser, TOK_COMMA)) {
                    break;
                }
            }
        }
        if (!parser_expect(parser, TOK_EOL)) {
            ast_destroy(case_node);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        case_body = parse_statement_sequence(parser, 0);
        if (case_body == (AST_NODE *)0) {
            ast_destroy(case_node);
            ast_destroy(node);
            return (AST_NODE *)0;
        }
        ast_append(case_node, case_body);
        ast_append(node, case_node);
    }

    if (!parser_expect_end_pair(parser, TOK_SELECT)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    return node;
}

static AST_NODE *parse_option_base(PARSER *parser)
{
    AST_NODE *node;
    TOKEN start;

    start = parser->current;
    node = ast_new(parser, AST_OPTION_BASE, &start);
    parser_advance(parser);
    if (node == (AST_NODE *)0 || !parser_expect(parser, TOK_BASE)) {
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    if (parser->current.type != TOK_INTEGER_LITERAL ||
        parser->current.integer > 1UL) {
        parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
        ast_destroy(node);
        return (AST_NODE *)0;
    }
    node->number = parser->current.integer;
    parser_advance(parser);
    return node;
}

static AST_NODE *parse_label(PARSER *parser)
{
    AST_NODE *node;
    TOKEN token;

    token = parser->current;
    if (token.type == TOK_LINE_NUMBER) {
        node = ast_new(parser, AST_LABEL, &token);
        parser_advance(parser);
        if (parser->current.type == TOK_COLON) {
            parser_advance(parser);
        }
        return node;
    }
    if (token.type == TOK_IDENTIFIER && parser->lookahead.type == TOK_COLON) {
        node = ast_new(parser, AST_LABEL, &token);
        parser_advance(parser);
        parser_advance(parser); /* colon */
        node->operation = TOK_IDENTIFIER;
        return node;
    }
    return (AST_NODE *)0;
}

static AST_NODE *parse_statement(PARSER *parser)
{
    AST_NODE *node;
    TOKEN start;

    if (parser->failed) {
        return (AST_NODE *)0;
    }

    switch (parser->current.type) {
        case TOK_REM:
            node = new_from_current(parser, AST_REM);
            parser_advance(parser);
            return node;
        case TOK_PRINT:
            return parse_print(parser);
        case TOK_INPUT:
        case TOK_LINE:
            if (parser->current.type == TOK_LINE) {
                if (parser->lookahead.type != TOK_INPUT) {
                    parser_fail(parser, PARSER_ERROR_INVALID_STATEMENT);
                    return (AST_NODE *)0;
                }
                return parse_input(parser, 1);
            }
            return parse_input(parser, 0);
        case TOK_LET:
            return parse_assignment(parser, 1);
        case TOK_IDENTIFIER:
            return parse_assignment(parser, 0);
        case TOK_DIM:
            return parse_dim(parser);
        case TOK_GLOBAL:
            return parse_global(parser);
        case TOK_IF:
            return parse_if(parser);
        case TOK_FOR:
            return parse_for(parser);
        case TOK_WHILE:
            return parse_while(parser);
        case TOK_DO:
            return parse_do(parser);
        case TOK_EXIT:
            start = parser->current;
            parser_advance(parser);
            node = ast_new(parser, AST_EXIT, &start);
            if (parser->current.type != TOK_FOR &&
                parser->current.type != TOK_DO &&
                parser->current.type != TOK_WHILE) {
                parser_fail(parser, PARSER_ERROR_EXPECTED_TOKEN);
                ast_destroy(node);
                return (AST_NODE *)0;
            }
            node->operation = parser->current.type;
            parser_advance(parser);
            return node;
        case TOK_CALL:
            return parse_call_statement(parser);
        case TOK_GOTO:
            return parse_branch_statement(parser, AST_GOTO);
        case TOK_GOSUB:
            return parse_branch_statement(parser, AST_GOSUB);
        case TOK_RETURN:
            return parse_simple_control(parser, AST_RETURN);
        case TOK_STOP:
            return parse_simple_control(parser, AST_STOP);
        case TOK_END:
            if (parser->lookahead.type == TOK_IF ||
                parser->lookahead.type == TOK_SUB ||
                parser->lookahead.type == TOK_FUNCTION ||
                parser->lookahead.type == TOK_SELECT) {
                parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
                return (AST_NODE *)0;
            }
            return parse_simple_control(parser, AST_END);
        case TOK_CLS:
            return parse_simple_control(parser, AST_CLS);
        case TOK_COLOR:
            return parse_color(parser);
        case TOK_LOCATE:
            return parse_locate(parser);
        case TOK_OPEN:
            return parse_open(parser);
        case TOK_CLOSE:
            return parse_close(parser);
        case TOK_GET:
            return parse_get_put(parser, 1);
        case TOK_PUT:
            return parse_get_put(parser, 0);
        case TOK_ON:
            if (parser->lookahead.type == TOK_ERROR_HANDLER) {
                return parse_on_error(parser);
            }
            return parse_on_branch(parser);
        case TOK_RANDOMIZE:
            return parse_randomize(parser);
        case TOK_RESUME:
            return parse_resume(parser);
        case TOK_DATA:
            return parse_data(parser);
        case TOK_READ:
            return parse_read(parser);
        case TOK_RESTORE:
            start = parser->current;
            node = ast_new(parser, AST_RESTORE, &start);
            if (node != (AST_NODE *)0) {
                node->text = (const char *)0;
                node->text_length = 0UL;
                node->number = 0UL;
                node->operation = (TOKEN_TYPE)0;
            }
            parser_advance(parser);
            if (parser->current.type == TOK_IDENTIFIER ||
                parser->current.type == TOK_INTEGER_LITERAL) {
                if (!parse_branch_target(parser, node)) {
                    ast_destroy(node);
                    return (AST_NODE *)0;
                }
            }
            return node;
        case TOK_SUB:
            return parse_sub_function(parser, 0);
        case TOK_FUNCTION:
            return parse_sub_function(parser, 1);
        case TOK_SELECT:
            return parse_select(parser);
        case TOK_OPTION:
            return parse_option_base(parser);
        default:
            parser_fail(parser, PARSER_ERROR_INVALID_STATEMENT);
            return (AST_NODE *)0;
    }
}

static AST_NODE *parse_statement_sequence(PARSER *parser, int inline_mode)
{
    AST_NODE *block;
    AST_NODE *statement;
    AST_NODE *label;

    block = ast_new(parser, AST_BLOCK, (const TOKEN *)0);
    if (block == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }

    while (!parser->failed && parser->current.type != TOK_EOF &&
           !is_block_terminator(parser) &&
           !(inline_mode && (parser->current.type == TOK_ELSE ||
                             parser->current.type == TOK_EOL))) {
        if (parser_accept(parser, TOK_EOL)) {
            continue;
        }

        label = parse_label(parser);
        if (label != (AST_NODE *)0) {
            ast_append(block, label);
            if (parser->failed) {
                ast_destroy(block);
                return (AST_NODE *)0;
            }
            if (parser->current.type == TOK_EOL) {
                parser_advance(parser);
                continue;
            }
            /* A numbered line may label a block terminator, for example
             * "170 NEXT X".  Keep the label in the current body, but leave
             * NEXT/WEND/LOOP/ELSE/END IF/CASE for the owning parser. */
            if (is_block_terminator(parser)) {
                break;
            }
        }

        statement = parse_statement(parser);
        if (statement == (AST_NODE *)0) {
            ast_destroy(block);
            return (AST_NODE *)0;
        }
        ast_append(block, statement);

        if (parser->current.type == TOK_COLON) {
            parser_advance(parser);
            continue;
        }
        if (parser->current.type == TOK_EOL) {
            if (inline_mode) {
                break;
            }
            parser_advance(parser);
            continue;
        }
        if (parser->current.type == TOK_EOF ||
            is_block_terminator(parser) ||
            (inline_mode && parser->current.type == TOK_ELSE)) {
            break;
        }

        parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
    }

    if (parser->failed) {
        ast_destroy(block);
        return (AST_NODE *)0;
    }
    return block;
}

void parser_init(PARSER *parser, const char *source)
{
    if (parser == (PARSER *)0) {
        return;
    }

    memset(parser, 0, sizeof(PARSER));
    lexer_init(&parser->lexer, source);
    parser->current = parser_read_token(parser);
    if (!parser->failed) {
        parser->lookahead = parser_read_token(parser);
    } else {
        parser->lookahead.type = TOK_EOF;
        parser->lookahead.text = "";
        parser->lookahead.length = 0UL;
        parser->lookahead.offset = 0UL;
        parser->lookahead.integer = 0UL;
        parser->lookahead.line = parser->current.line;
        parser->lookahead.column = parser->current.column;
    }
}

int parser_parse(PARSER *parser, AST_NODE **program)
{
    AST_NODE *root;
    AST_NODE *body;

    if (program != (AST_NODE **)0) {
        *program = (AST_NODE *)0;
    }
    if (parser == (PARSER *)0 || program == (AST_NODE **)0) {
        return 0;
    }
    if (parser->failed) {
        return 0;
    }

    root = ast_new(parser, AST_PROGRAM, (const TOKEN *)0);
    if (root == (AST_NODE *)0) {
        return 0;
    }
    body = parse_statement_sequence(parser, 0);
    if (body == (AST_NODE *)0) {
        ast_destroy(root);
        return 0;
    }
    ast_append(root, body);

    if (parser->current.type != TOK_EOF && !parser->failed) {
        parser_fail(parser, PARSER_ERROR_UNEXPECTED_TOKEN);
    }
    if (parser->failed) {
        ast_destroy(root);
        return 0;
    }

    parser->program = root;
    *program = root;
    return 1;
}

void parser_destroy(PARSER *parser)
{
    if (parser == (PARSER *)0) {
        return;
    }
    lexer_destroy(&parser->lexer);
    parser->program = (AST_NODE *)0;
}

const char *parser_error_string(PARSER_ERROR error)
{
    switch (error) {
        case PARSER_ERROR_NONE: return "no parser error";
        case PARSER_ERROR_LEXER: return "lexical error";
        case PARSER_ERROR_UNEXPECTED_TOKEN: return "unexpected token";
        case PARSER_ERROR_EXPECTED_TOKEN: return "expected token not found";
        case PARSER_ERROR_INVALID_STATEMENT: return "invalid or unsupported statement";
        case PARSER_ERROR_MISSING_TERMINATOR: return "missing block terminator";
        case PARSER_ERROR_OUT_OF_MEMORY: return "out of memory";
        default: return "unknown parser error";
    }
}

const char *ast_node_type_name(AST_NODE_TYPE type)
{
    switch (type) {
        case AST_PROGRAM: return "PROGRAM";
        case AST_BLOCK: return "BLOCK";
        case AST_LABEL: return "LABEL";
        case AST_REM: return "REM";
        case AST_ASSIGN: return "ASSIGN";
        case AST_PRINT: return "PRINT";
        case AST_PRINT_ITEM: return "PRINT_ITEM";
        case AST_INPUT: return "INPUT";
        case AST_LINE_INPUT: return "LINE_INPUT";
        case AST_DIM: return "DIM";
        case AST_DIM_ITEM: return "DIM_ITEM";
        case AST_GLOBAL: return "GLOBAL";
        case AST_IF: return "IF";
        case AST_FOR: return "FOR";
        case AST_WHILE: return "WHILE";
        case AST_DO: return "DO";
        case AST_EXIT: return "EXIT";
        case AST_CALL_STATEMENT: return "CALL_STATEMENT";
        case AST_GOTO: return "GOTO";
        case AST_GOSUB: return "GOSUB";
        case AST_RETURN: return "RETURN";
        case AST_STOP: return "STOP";
        case AST_END: return "END";
        case AST_CLS: return "CLS";
        case AST_COLOR: return "COLOR";
        case AST_LOCATE: return "LOCATE";
        case AST_OPEN: return "OPEN";
        case AST_CLOSE: return "CLOSE";
        case AST_GET: return "GET";
        case AST_PUT: return "PUT";
        case AST_ON_ERROR_GOTO: return "ON_ERROR_GOTO";
        case AST_ON_BRANCH: return "ON_BRANCH";
        case AST_RANDOMIZE: return "RANDOMIZE";
        case AST_BRANCH_TARGET: return "BRANCH_TARGET";
        case AST_RESUME: return "RESUME";
        case AST_DATA: return "DATA";
        case AST_READ: return "READ";
        case AST_RESTORE: return "RESTORE";
        case AST_SUB_DECLARATION: return "SUB_DECLARATION";
        case AST_FUNCTION_DECLARATION: return "FUNCTION_DECLARATION";
        case AST_PARAMETER: return "PARAMETER";
        case AST_SELECT: return "SELECT";
        case AST_CASE: return "CASE";
        case AST_CASE_RANGE: return "CASE_RANGE";
        case AST_CASE_IS: return "CASE_IS";
        case AST_OPTION_BASE: return "OPTION_BASE";
        case AST_INTEGER_LITERAL: return "INTEGER_LITERAL";
        case AST_FLOAT_LITERAL: return "FLOAT_LITERAL";
        case AST_STRING_LITERAL: return "STRING_LITERAL";
        case AST_BOOLEAN_LITERAL: return "BOOLEAN_LITERAL";
        case AST_IDENTIFIER: return "IDENTIFIER";
        case AST_APPLY: return "APPLY";
        case AST_UNARY_EXPRESSION: return "UNARY_EXPRESSION";
        case AST_BINARY_EXPRESSION: return "BINARY_EXPRESSION";
        default: return "UNKNOWN_AST_NODE";
    }
}
