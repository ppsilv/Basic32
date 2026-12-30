#include "semantic.h"

#include "memory.h"

#include <string.h>
#include <errno.h>
#include <float.h>
#include <stdlib.h>

#define BASIC32_MAX_FILE_CHANNEL 16UL
#define BASIC32_MAX_INTEGER     2147483647UL
#define BASIC32_MIN_MAGNITUDE   2147483648UL

struct SEMANTIC_SYMBOL {
    const char *name;
    unsigned long name_length;
    SEMANTIC_TYPE type;
    int is_array;
    int is_parameter;
    int is_declared;
    int is_global_alias;
    SEMANTIC_SYMBOL *target;
    SEMANTIC_SYMBOL *next;
};

struct SEMANTIC_LABEL {
    const char *name;
    unsigned long name_length;
    unsigned long number;
    int is_numeric;
    SEMANTIC_LABEL *next;
};

struct SEMANTIC_SCOPE {
    SEMANTIC_SYMBOL *symbols;
    SEMANTIC_LABEL *labels;
    SEMANTIC_SUBPROGRAM *owner;
    SEMANTIC_SCOPE *next_all;
};

typedef struct SEMANTIC_PARAMETER {
    const char *name;
    unsigned long name_length;
    SEMANTIC_TYPE type;
    int is_array;
    struct SEMANTIC_PARAMETER *next;
} SEMANTIC_PARAMETER;

struct SEMANTIC_SUBPROGRAM {
    const char *name;
    unsigned long name_length;
    SEMANTIC_TYPE return_type;
    unsigned long parameter_count;
    int is_function;
    AST_NODE *declaration;
    AST_NODE *body;
    SEMANTIC_SCOPE *scope;
    SEMANTIC_PARAMETER *parameters;
    SEMANTIC_PARAMETER *last_parameter;
    SEMANTIC_SUBPROGRAM *next;
};

typedef struct {
    SEMANTIC *semantic;
    SEMANTIC_SCOPE *scope;
    SEMANTIC_SUBPROGRAM *subprogram;
    unsigned long for_depth;
    unsigned long while_depth;
    unsigned long do_depth;
    unsigned long nested_block_depth;
} SEMANTIC_CONTEXT;

static int is_intrinsic_name(const char *name, unsigned long length);

static void semantic_fail(SEMANTIC *semantic, SEMANTIC_ERROR error,
                          const AST_NODE *node)
{
    if (semantic == (SEMANTIC *)0 || semantic->error != SEMANTIC_ERROR_NONE) {
        return;
    }
    semantic->error = error;
    if (node != (const AST_NODE *)0) {
        semantic->error_line = node->line;
        semantic->error_column = node->column;
    }
}

static void *semantic_alloc(SEMANTIC *semantic, unsigned long size,
                            const AST_NODE *node)
{
    void *memory;

    memory = b32_memory_alloc(size);
    if (memory == (void *)0) {
        semantic_fail(semantic, SEMANTIC_ERROR_OUT_OF_MEMORY, node);
        return (void *)0;
    }
    memset(memory, 0, (size_t)size);
    return memory;
}

static int ascii_equal(const char *left, unsigned long left_length,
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

static SEMANTIC_TYPE type_from_name(const char *name,
                                    unsigned long name_length)
{
    if (name != (const char *)0 && name_length > 0UL &&
        name[name_length - 1UL] == '$') {
        return SEM_TYPE_STRING;
    }
    return SEM_TYPE_INTEGER;
}

static SEMANTIC_TYPE type_from_token(TOKEN_TYPE token)
{
    if (token == TOK_STRING) {
        return SEM_TYPE_STRING;
    }
    if (token == TOK_INTEGER) {
        return SEM_TYPE_INTEGER;
    }
    if (token == TOK_DOUBLE) {
        return SEM_TYPE_DOUBLE;
    }
    return SEM_TYPE_INVALID;
}

static SEMANTIC_SCOPE *scope_new(SEMANTIC *semantic,
                                 SEMANTIC_SUBPROGRAM *owner,
                                 const AST_NODE *node)
{
    SEMANTIC_SCOPE *scope;

    scope = (SEMANTIC_SCOPE *)semantic_alloc(semantic,
             (unsigned long)sizeof(SEMANTIC_SCOPE), node);
    if (scope == (SEMANTIC_SCOPE *)0) {
        return (SEMANTIC_SCOPE *)0;
    }
    scope->owner = owner;
    scope->next_all = semantic->all_scopes;
    semantic->all_scopes = scope;
    return scope;
}

static SEMANTIC_SYMBOL *scope_find_symbol(SEMANTIC_SCOPE *scope,
                                          const char *name,
                                          unsigned long name_length)
{
    SEMANTIC_SYMBOL *symbol;

    symbol = (scope != (SEMANTIC_SCOPE *)0) ? scope->symbols :
             (SEMANTIC_SYMBOL *)0;
    while (symbol != (SEMANTIC_SYMBOL *)0) {
        if (ascii_equal(symbol->name, symbol->name_length,
                        name, name_length)) {
            return symbol;
        }
        symbol = symbol->next;
    }
    return (SEMANTIC_SYMBOL *)0;
}

static SEMANTIC_SYMBOL *symbol_new(SEMANTIC *semantic,
                                   SEMANTIC_SCOPE *scope,
                                   const char *name,
                                   unsigned long name_length,
                                   SEMANTIC_TYPE type,
                                   int is_array,
                                   int is_declared,
                                   const AST_NODE *node)
{
    SEMANTIC_SYMBOL *symbol;

    symbol = (SEMANTIC_SYMBOL *)semantic_alloc(semantic,
              (unsigned long)sizeof(SEMANTIC_SYMBOL), node);
    if (symbol == (SEMANTIC_SYMBOL *)0) {
        return (SEMANTIC_SYMBOL *)0;
    }
    symbol->name = name;
    symbol->name_length = name_length;
    symbol->type = type;
    symbol->is_array = is_array;
    symbol->is_declared = is_declared;
    symbol->next = scope->symbols;
    scope->symbols = symbol;
    return symbol;
}

static SEMANTIC_SYMBOL *effective_symbol(SEMANTIC_SYMBOL *symbol)
{
    if (symbol != (SEMANTIC_SYMBOL *)0 && symbol->is_global_alias &&
        symbol->target != (SEMANTIC_SYMBOL *)0) {
        return symbol->target;
    }
    return symbol;
}

static SEMANTIC_SYMBOL *variable_get(SEMANTIC_CONTEXT *context,
                                     const char *name,
                                     unsigned long name_length,
                                     int create,
                                     const AST_NODE *node)
{
    SEMANTIC_SYMBOL *symbol;
    SEMANTIC_TYPE type;

    symbol = scope_find_symbol(context->scope, name, name_length);
    if (symbol != (SEMANTIC_SYMBOL *)0) {
        return effective_symbol(symbol);
    }
    if (!create) {
        return (SEMANTIC_SYMBOL *)0;
    }
    type = type_from_name(name, name_length);
    return symbol_new(context->semantic, context->scope, name, name_length,
                      type, 0, 0, node);
}

static SEMANTIC_SUBPROGRAM *find_subprogram(SEMANTIC *semantic,
                                            const char *name,
                                            unsigned long name_length)
{
    SEMANTIC_SUBPROGRAM *subprogram;

    subprogram = semantic->subprograms;
    while (subprogram != (SEMANTIC_SUBPROGRAM *)0) {
        if (ascii_equal(subprogram->name, subprogram->name_length,
                        name, name_length)) {
            return subprogram;
        }
        subprogram = subprogram->next;
    }
    return (SEMANTIC_SUBPROGRAM *)0;
}

static AST_NODE *child_at(AST_NODE *node, unsigned long index)
{
    AST_NODE *child;

    child = (node != (AST_NODE *)0) ? node->first_child : (AST_NODE *)0;
    while (child != (AST_NODE *)0 && index > 0UL) {
        child = child->next;
        index--;
    }
    return child;
}

static unsigned long count_children(const AST_NODE *node)
{
    unsigned long count;
    const AST_NODE *child;

    count = 0UL;
    child = (node != (const AST_NODE *)0) ? node->first_child :
            (const AST_NODE *)0;
    while (child != (const AST_NODE *)0) {
        count++;
        child = child->next;
    }
    return count;
}

static SEMANTIC_TYPE analyze_expression(SEMANTIC_CONTEXT *context,
                                        AST_NODE *node);
static int analyze_block(SEMANTIC_CONTEXT *context, AST_NODE *block);

static int require_integer(SEMANTIC_CONTEXT *context,
                           SEMANTIC_TYPE type,
                           const AST_NODE *node);

static int require_string(SEMANTIC_CONTEXT *context,
                          SEMANTIC_TYPE type,
                          const AST_NODE *node)
{
    if (type != SEM_TYPE_STRING) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
        return 0;
    }
    return 1;
}

/* Returns zero when the name is not an intrinsic; otherwise returns its type. */
static SEMANTIC_TYPE analyze_intrinsic(SEMANTIC_CONTEXT *context,
                                       AST_NODE *node,
                                       int *handled)
{
    unsigned long count;
    AST_NODE *a;
    AST_NODE *b;
    AST_NODE *c;
    SEMANTIC_TYPE ta;
    SEMANTIC_TYPE tb;
    int kind;

    *handled = 1;
    count = count_children(node);
    a = child_at(node, 0UL);
    b = child_at(node, 1UL);
    c = child_at(node, 2UL);
    kind = 0;

    if (ascii_equal(node->text, node->text_length, "LEN", 3UL)) kind = 1;
    else if (ascii_equal(node->text, node->text_length, "LEFT$", 5UL)) kind = 2;
    else if (ascii_equal(node->text, node->text_length, "RIGHT$", 6UL)) kind = 3;
    else if (ascii_equal(node->text, node->text_length, "MID$", 4UL)) kind = 4;
    else if (ascii_equal(node->text, node->text_length, "INSTR", 5UL)) kind = 5;
    else if (ascii_equal(node->text, node->text_length, "CHR$", 4UL)) kind = 6;
    else if (ascii_equal(node->text, node->text_length, "ASC", 3UL)) kind = 7;
    else if (ascii_equal(node->text, node->text_length, "STR$", 4UL)) kind = 8;
    else if (ascii_equal(node->text, node->text_length, "VAL", 3UL)) kind = 9;
    else if (ascii_equal(node->text, node->text_length, "SPACE$", 6UL)) kind = 10;
    else if (ascii_equal(node->text, node->text_length, "STRING$", 7UL)) kind = 11;
    else if (ascii_equal(node->text, node->text_length, "ABS", 3UL)) kind = 12;
    else if (ascii_equal(node->text, node->text_length, "SGN", 3UL)) kind = 13;
    else if (ascii_equal(node->text, node->text_length, "MIN", 3UL)) kind = 14;
    else if (ascii_equal(node->text, node->text_length, "MAX", 3UL)) kind = 15;
    else if (ascii_equal(node->text, node->text_length, "SQR", 3UL)) kind = 16;
    else if (ascii_equal(node->text, node->text_length, "RND", 3UL)) kind = 17;
    else if (ascii_equal(node->text, node->text_length, "DATE$", 5UL)) kind = 18;
    else if (ascii_equal(node->text, node->text_length, "TIME$", 5UL)) kind = 19;
    else if (ascii_equal(node->text, node->text_length, "TIMER", 5UL)) kind = 20;
    else if (ascii_equal(node->text, node->text_length, "INKEY$", 6UL)) kind = 21;
    else if (ascii_equal(node->text, node->text_length, "UCASE$", 6UL)) kind = 22;
    else if (ascii_equal(node->text, node->text_length, "LCASE$", 6UL)) kind = 23;
    else if (ascii_equal(node->text, node->text_length, "LTRIM$", 6UL)) kind = 24;
    else if (ascii_equal(node->text, node->text_length, "RTRIM$", 6UL)) kind = 25;
    else if (ascii_equal(node->text, node->text_length, "TRIM$", 5UL)) kind = 26;
    else if (ascii_equal(node->text, node->text_length, "REVERSE$", 8UL)) kind = 27;
    else if (ascii_equal(node->text, node->text_length, "GCD", 3UL)) kind = 28;
    else if (ascii_equal(node->text, node->text_length, "LCM", 3UL)) kind = 29;
    else if (ascii_equal(node->text, node->text_length, "CLAMP", 5UL)) kind = 30;
    else if (ascii_equal(node->text, node->text_length, "ISODD", 5UL)) kind = 31;
    else if (ascii_equal(node->text, node->text_length, "ISEVEN", 6UL)) kind = 32;
    else if (ascii_equal(node->text, node->text_length, "HEX$", 4UL)) kind = 33;
    else if (ascii_equal(node->text, node->text_length, "OCT$", 4UL)) kind = 34;
    else if (ascii_equal(node->text, node->text_length, "BIN$", 4UL)) kind = 35;
    else if (ascii_equal(node->text, node->text_length, "HEXVAL", 6UL)) kind = 36;
    else if (ascii_equal(node->text, node->text_length, "OCTVAL", 6UL)) kind = 37;
    else if (ascii_equal(node->text, node->text_length, "BINVAL", 6UL)) kind = 38;
    else {
        *handled = 0;
        return SEM_TYPE_INVALID;
    }

    if ((kind == 1 || kind == 6 || kind == 7 || kind == 8 || kind == 9 ||
         kind == 10 || kind == 12 || kind == 13 || kind == 16) && count != 1UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if ((kind == 2 || kind == 3 || kind == 11 || kind == 14 || kind == 15 ||
         kind == 28 || kind == 29) && count != 2UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if (((kind >= 22 && kind <= 27) ||
         (kind >= 31 && kind <= 38)) && count != 1UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if (kind == 4 && (count < 2UL || count > 3UL)) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if (kind == 5 && count != 2UL && count != 3UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if ((kind == 30) && count != 3UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if ((kind >= 22 && kind <= 27) || (kind >= 36 && kind <= 38)) {
        if (!require_string(context, analyze_expression(context, a), a)) {
            return SEM_TYPE_INVALID;
        }
        return (kind >= 36) ? SEM_TYPE_INTEGER : SEM_TYPE_STRING;
    }
    if ((kind == 18 || kind == 19 || kind == 20 || kind == 21) && count != 0UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }
    if (kind == 21) {
        return SEM_TYPE_STRING;
    }
    if (kind == 17 && count > 1UL) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT, node);
        return SEM_TYPE_INVALID;
    }

    if (kind == 1 || kind == 7 || kind == 9) {
        if (!require_string(context, analyze_expression(context, a), a)) {
            return SEM_TYPE_INVALID;
        }
        return (kind == 1 || kind == 7) ? SEM_TYPE_INTEGER : SEM_TYPE_INTEGER;
    }
    if (kind == 2 || kind == 3 || kind == 4) {
        if (!require_string(context, analyze_expression(context, a), a) ||
            !require_integer(context, analyze_expression(context, b), b)) {
            return SEM_TYPE_INVALID;
        }
        if (kind == 4 && c != (AST_NODE *)0 &&
            !require_integer(context, analyze_expression(context, c), c)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_STRING;
    }
    if (kind == 5) {
        if (count == 2UL) {
            if (!require_string(context, analyze_expression(context, a), a) ||
                !require_string(context, analyze_expression(context, b), b)) {
                return SEM_TYPE_INVALID;
            }
        } else {
            if (!require_integer(context, analyze_expression(context, a), a) ||
                !require_string(context, analyze_expression(context, b), b) ||
                !require_string(context, analyze_expression(context, c), c)) {
                return SEM_TYPE_INVALID;
            }
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind == 6 || kind == 8 || kind == 10 || kind == 12 ||
        kind == 13 || kind == 16) {
        ta = analyze_expression(context, a);
        if (!require_integer(context, ta, a)) {
            return SEM_TYPE_INVALID;
        }
        return (kind == 6 || kind == 8 || kind == 10) ?
               SEM_TYPE_STRING : SEM_TYPE_INTEGER;
    }
    if (kind == 11) {
        ta = analyze_expression(context, a);
        tb = analyze_expression(context, b);
        if (!require_integer(context, ta, a) ||
            (tb != SEM_TYPE_INTEGER && tb != SEM_TYPE_STRING)) {
            if (context->semantic->error == SEMANTIC_ERROR_NONE) {
                semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, b);
            }
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_STRING;
    }
    if (kind == 14 || kind == 15) {
        if (!require_integer(context, analyze_expression(context, a), a) ||
            !require_integer(context, analyze_expression(context, b), b)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind == 28 || kind == 29) {
        if (!require_integer(context, analyze_expression(context, a), a) ||
            !require_integer(context, analyze_expression(context, b), b)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind == 30) {
        if (!require_integer(context, analyze_expression(context, a), a) ||
            !require_integer(context, analyze_expression(context, b), b) ||
            !require_integer(context, analyze_expression(context, c), c)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind == 31 || kind == 32) {
        if (!require_integer(context, analyze_expression(context, a), a)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind >= 33 && kind <= 35) {
        if (!require_integer(context, analyze_expression(context, a), a)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_STRING;
    }
    if (kind == 17) {
        if (a != (AST_NODE *)0 &&
            !require_integer(context, analyze_expression(context, a), a)) {
            return SEM_TYPE_INVALID;
        }
        return SEM_TYPE_INTEGER;
    }
    if (kind == 18 || kind == 19) {
        return SEM_TYPE_STRING;
    }
    if (kind == 20) {
        return SEM_TYPE_INTEGER;
    }
    return SEM_TYPE_INVALID;
}

static int require_integer(SEMANTIC_CONTEXT *context,
                           SEMANTIC_TYPE type,
                           const AST_NODE *node)
{
    if (type != SEM_TYPE_INTEGER) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
        return 0;
    }
    return 1;
}

static int is_numeric_type(SEMANTIC_TYPE type)
{
    return type == SEM_TYPE_INTEGER || type == SEM_TYPE_DOUBLE;
}

static int require_numeric(SEMANTIC_CONTEXT *context,
                           SEMANTIC_TYPE type,
                           const AST_NODE *node)
{
    if (!is_numeric_type(type)) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
        return 0;
    }
    return 1;
}

static int require_assignable(SEMANTIC_CONTEXT *context,
                              SEMANTIC_TYPE destination,
                              SEMANTIC_TYPE source,
                              const AST_NODE *node)
{
    if (destination == source ||
        (destination == SEM_TYPE_DOUBLE && source == SEM_TYPE_INTEGER)) {
        return 1;
    }
    semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
    return 0;
}

static int require_same_type(SEMANTIC_CONTEXT *context,
                             SEMANTIC_TYPE left,
                             SEMANTIC_TYPE right,
                             const AST_NODE *node)
{
    if (left == SEM_TYPE_INVALID || right == SEM_TYPE_INVALID ||
        left != right) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
        return 0;
    }
    return 1;
}

static SEMANTIC_TYPE analyze_lvalue(SEMANTIC_CONTEXT *context,
                                    AST_NODE *node)
{
    SEMANTIC_SYMBOL *symbol;
    AST_NODE *index;
    SEMANTIC_TYPE index_type;

    if (node == (AST_NODE *)0) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_DECLARATION,
                      node);
        return SEM_TYPE_INVALID;
    }

    if (node->type == AST_IDENTIFIER) {
        if (ascii_equal(node->text, node->text_length, "ERR", 3UL) ||
            ascii_equal(node->text, node->text_length, "ERR$", 4UL) ||
            is_intrinsic_name(node->text, node->text_length)) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_READ_ONLY_BUILTIN, node);
            return SEM_TYPE_INVALID;
        }
        symbol = variable_get(context, node->text, node->text_length, 1, node);
        if (symbol == (SEMANTIC_SYMBOL *)0) {
            return SEM_TYPE_INVALID;
        }
        if (symbol->is_array) {
            semantic_fail(context->semantic, SEMANTIC_ERROR_NOT_ARRAY, node);
            return SEM_TYPE_INVALID;
        }
        if (symbol->type == SEM_TYPE_STRING) {
            node->flags |= AST_FLAG_TYPE_STRING;
            node->flags &= ~AST_FLAG_TYPE_DOUBLE;
        } else if (symbol->type == SEM_TYPE_DOUBLE) {
            node->flags |= AST_FLAG_TYPE_DOUBLE;
            node->flags &= ~AST_FLAG_TYPE_STRING;
        } else {
            node->flags &= ~(AST_FLAG_TYPE_STRING | AST_FLAG_TYPE_DOUBLE);
        }
        return symbol->type;
    }

    if (node->type == AST_APPLY) {
        symbol = variable_get(context, node->text, node->text_length, 0, node);
        if (symbol == (SEMANTIC_SYMBOL *)0) {
            semantic_fail(context->semantic, SEMANTIC_ERROR_UNDECLARED_ARRAY,
                          node);
            return SEM_TYPE_INVALID;
        }
        if (!symbol->is_array) {
            semantic_fail(context->semantic, SEMANTIC_ERROR_NOT_ARRAY, node);
            return SEM_TYPE_INVALID;
        }
        if (count_children(node) != 1UL) {
            semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_DECLARATION,
                          node);
            return SEM_TYPE_INVALID;
        }
        index = node->first_child;
        index_type = analyze_expression(context, index);
        if (!require_integer(context, index_type, index)) {
            return SEM_TYPE_INVALID;
        }
        if (symbol->type == SEM_TYPE_STRING) {
            node->flags |= AST_FLAG_TYPE_STRING;
            node->flags &= ~AST_FLAG_TYPE_DOUBLE;
        } else if (symbol->type == SEM_TYPE_DOUBLE) {
            node->flags |= AST_FLAG_TYPE_DOUBLE;
            node->flags &= ~AST_FLAG_TYPE_STRING;
        } else {
            node->flags &= ~(AST_FLAG_TYPE_STRING | AST_FLAG_TYPE_DOUBLE);
        }
        return symbol->type;
    }

    semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_DECLARATION, node);
    return SEM_TYPE_INVALID;
}

static int analyze_call_arguments(SEMANTIC_CONTEXT *context,
                                  SEMANTIC_SUBPROGRAM *subprogram,
                                  AST_NODE *arguments,
                                  const AST_NODE *call_node)
{
    SEMANTIC_PARAMETER *parameter;
    AST_NODE *argument;
    SEMANTIC_SYMBOL *array_symbol;
    SEMANTIC_TYPE actual_type;
    unsigned long count;

    parameter = subprogram->parameters;
    argument = arguments;
    count = 0UL;

    while (parameter != (SEMANTIC_PARAMETER *)0 &&
           argument != (AST_NODE *)0) {
        if (parameter->is_array) {
            if (argument->type != AST_IDENTIFIER) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_ARGUMENT_TYPE, argument);
                return 0;
            }
            array_symbol = variable_get(context, argument->text,
                                        argument->text_length, 0, argument);
            if (array_symbol == (SEMANTIC_SYMBOL *)0 ||
                !array_symbol->is_array || array_symbol->type != parameter->type) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_ARGUMENT_TYPE, argument);
                return 0;
            }
        } else {
            actual_type = analyze_expression(context, argument);
            if (actual_type != parameter->type &&
                !(parameter->type == SEM_TYPE_DOUBLE &&
                  actual_type == SEM_TYPE_INTEGER)) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_ARGUMENT_TYPE, argument);
                return 0;
            }
        }
        parameter = parameter->next;
        argument = argument->next;
        count++;
    }

    if (parameter != (SEMANTIC_PARAMETER *)0 ||
        argument != (AST_NODE *)0 || count != subprogram->parameter_count) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_ARGUMENT_COUNT,
                      call_node);
        return 0;
    }
    return 1;
}

static SEMANTIC_TYPE analyze_integer_literal(SEMANTIC_CONTEXT *context,
                                             AST_NODE *node,
                                             int allow_min_magnitude)
{
    if (node->number > BASIC32_MAX_INTEGER &&
        !(allow_min_magnitude && node->number == BASIC32_MIN_MAGNITUDE)) {
        semantic_fail(context->semantic,
                      SEMANTIC_ERROR_INVALID_INTEGER_LITERAL, node);
        return SEM_TYPE_INVALID;
    }
    return SEM_TYPE_INTEGER;
}

static SEMANTIC_TYPE analyze_float_literal(SEMANTIC_CONTEXT *context,
                                           AST_NODE *node)
{
    char *text;
    char *end;
    unsigned long length;
    double value;

    if (node->text == (const char *)0 || node->text_length == 0UL ||
        node->text_length > (unsigned long)(~0UL) - 2UL) {
        semantic_fail(context->semantic,
                      SEMANTIC_ERROR_INVALID_FLOAT_LITERAL, node);
        return SEM_TYPE_INVALID;
    }
    length = node->text_length;
    text = (char *)b32_memory_alloc(length + 2UL);
    if (text == (char *)0) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_OUT_OF_MEMORY, node);
        return SEM_TYPE_INVALID;
    }
    if ((node->flags & AST_FLAG_NEGATIVE) != 0) {
        text[0] = '-';
        memcpy(text + 1, node->text, (size_t)length);
        text[length + 1UL] = '\0';
        length++;
    } else {
        memcpy(text, node->text, (size_t)length);
        text[length] = '\0';
    }
    errno = 0;
    value = strtod(text, &end);
    if (end != text + length || errno == ERANGE || value != value ||
        value > DBL_MAX || value < -DBL_MAX) {
        b32_memory_free(text);
        semantic_fail(context->semantic,
                      SEMANTIC_ERROR_INVALID_FLOAT_LITERAL, node);
        return SEM_TYPE_INVALID;
    }
    b32_memory_free(text);
    return SEM_TYPE_DOUBLE;
}

static SEMANTIC_TYPE analyze_expression(SEMANTIC_CONTEXT *context,
                                        AST_NODE *node)
{
    AST_NODE *left;
    AST_NODE *right;
    SEMANTIC_SYMBOL *symbol;
    SEMANTIC_SUBPROGRAM *subprogram;
    SEMANTIC_TYPE left_type;
    SEMANTIC_TYPE right_type;
    int intrinsic_handled;

    if (node == (AST_NODE *)0 || context->semantic->error != SEMANTIC_ERROR_NONE) {
        return SEM_TYPE_INVALID;
    }

    switch (node->type) {
        case AST_INTEGER_LITERAL:
            return analyze_integer_literal(context, node, 0);

        case AST_FLOAT_LITERAL:
            return analyze_float_literal(context, node);

        case AST_STRING_LITERAL:
            return SEM_TYPE_STRING;

        case AST_BOOLEAN_LITERAL:
            return SEM_TYPE_INTEGER;

        case AST_IDENTIFIER:
            if (ascii_equal(node->text, node->text_length, "ERR", 3UL)) {
                return SEM_TYPE_INTEGER;
            }
            if (ascii_equal(node->text, node->text_length, "ERR$", 4UL) ||
                ascii_equal(node->text, node->text_length, "DATE$", 5UL) ||
                ascii_equal(node->text, node->text_length, "TIME$", 5UL) ||
                ascii_equal(node->text, node->text_length, "INKEY$", 6UL)) {
                return SEM_TYPE_STRING;
            }
            if (ascii_equal(node->text, node->text_length, "TIMER", 5UL)) {
                return SEM_TYPE_INTEGER;
            }
            if (is_intrinsic_name(node->text, node->text_length)) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_READ_ONLY_BUILTIN, node);
                return SEM_TYPE_INVALID;
            }
            symbol = variable_get(context, node->text, node->text_length,
                                  1, node);
            if (symbol == (SEMANTIC_SYMBOL *)0) {
                return SEM_TYPE_INVALID;
            }
            if (symbol->is_array) {
                semantic_fail(context->semantic, SEMANTIC_ERROR_NOT_ARRAY,
                              node);
                return SEM_TYPE_INVALID;
            }
            return symbol->type;

        case AST_APPLY:
            left_type = analyze_intrinsic(context, node, &intrinsic_handled);
            if (intrinsic_handled) {
                return left_type;
            }
            if (ascii_equal(node->text, node->text_length, "EOF", 3UL)) {
                if (count_children(node) != 1UL) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_ARGUMENT_COUNT, node);
                    return SEM_TYPE_INVALID;
                }
                left = node->first_child;
                if (!require_integer(context, analyze_expression(context, left),
                                     left)) {
                    return SEM_TYPE_INVALID;
                }
                return SEM_TYPE_INTEGER;
            }
            if (ascii_equal(node->text, node->text_length,
                            "SCREENWIDTH", 11UL) ||
                ascii_equal(node->text, node->text_length,
                            "SCREENHEIGHT", 12UL)) {
                if (count_children(node) != 0UL) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_ARGUMENT_COUNT, node);
                    return SEM_TYPE_INVALID;
                }
                return SEM_TYPE_INTEGER;
            }
            subprogram = find_subprogram(context->semantic,
                                         node->text, node->text_length);
            if (subprogram != (SEMANTIC_SUBPROGRAM *)0) {
                if (!subprogram->is_function) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_WRONG_SUBPROGRAM_KIND, node);
                    return SEM_TYPE_INVALID;
                }
                if (!analyze_call_arguments(context, subprogram,
                                            node->first_child, node)) {
                    return SEM_TYPE_INVALID;
                }
                return subprogram->return_type;
            }
            symbol = variable_get(context, node->text, node->text_length,
                                  0, node);
            if (symbol == (SEMANTIC_SYMBOL *)0) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_UNDECLARED_ARRAY, node);
                return SEM_TYPE_INVALID;
            }
            if (!symbol->is_array) {
                semantic_fail(context->semantic, SEMANTIC_ERROR_NOT_ARRAY, node);
                return SEM_TYPE_INVALID;
            }
            if (count_children(node) != 1UL) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_DECLARATION, node);
                return SEM_TYPE_INVALID;
            }
            left = node->first_child;
            left_type = analyze_expression(context, left);
            if (!require_integer(context, left_type, left)) {
                return SEM_TYPE_INVALID;
            }
            return symbol->type;

        case AST_UNARY_EXPRESSION:
            left = node->first_child;
            if (left == (AST_NODE *)0 || left->next != (AST_NODE *)0) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, node);
                return SEM_TYPE_INVALID;
            }
            if (node->operation == TOK_MINUS &&
                left->type == AST_INTEGER_LITERAL &&
                left->number == BASIC32_MIN_MAGNITUDE) {
                return analyze_integer_literal(context, left, 1);
            }
            left_type = analyze_expression(context, left);
            if (node->operation != TOK_PLUS &&
                node->operation != TOK_MINUS &&
                node->operation != TOK_NOT) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, node);
                return SEM_TYPE_INVALID;
            }
            if (node->operation == TOK_NOT) {
                if (!require_integer(context, left_type, node)) {
                    return SEM_TYPE_INVALID;
                }
                return SEM_TYPE_INTEGER;
            }
            if (!require_numeric(context, left_type, node)) {
                return SEM_TYPE_INVALID;
            }
            return left_type;

        case AST_BINARY_EXPRESSION:
            left = node->first_child;
            right = (left != (AST_NODE *)0) ? left->next :
                    (AST_NODE *)0;
            if (left == (AST_NODE *)0 || right == (AST_NODE *)0 ||
                right->next != (AST_NODE *)0) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, node);
                return SEM_TYPE_INVALID;
            }
            left_type = analyze_expression(context, left);
            right_type = analyze_expression(context, right);
            if (context->semantic->error != SEMANTIC_ERROR_NONE) {
                return SEM_TYPE_INVALID;
            }

            if (node->operation == TOK_PLUS) {
                if (left_type == SEM_TYPE_STRING &&
                    right_type == SEM_TYPE_STRING) {
                    return SEM_TYPE_STRING;
                }
                if (is_numeric_type(left_type) &&
                    is_numeric_type(right_type)) {
                    return (left_type == SEM_TYPE_DOUBLE ||
                            right_type == SEM_TYPE_DOUBLE) ?
                           SEM_TYPE_DOUBLE : SEM_TYPE_INTEGER;
                }
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_TYPE_MISMATCH, node);
                return SEM_TYPE_INVALID;
            }

            if (node->operation == TOK_EQUAL ||
                node->operation == TOK_NOT_EQUAL ||
                node->operation == TOK_LESS ||
                node->operation == TOK_GREATER ||
                node->operation == TOK_LESS_EQUAL ||
                node->operation == TOK_GREATER_EQUAL) {
                if (!((left_type == SEM_TYPE_STRING &&
                       right_type == SEM_TYPE_STRING) ||
                      (is_numeric_type(left_type) &&
                       is_numeric_type(right_type)))) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_TYPE_MISMATCH, node);
                    return SEM_TYPE_INVALID;
                }
                return SEM_TYPE_INTEGER;
            }

            if (node->operation == TOK_MINUS ||
                node->operation == TOK_MULTIPLY ||
                node->operation == TOK_DIVIDE ||
                node->operation == TOK_POWER) {
                if (!require_numeric(context, left_type, left) ||
                    !require_numeric(context, right_type, right)) {
                    return SEM_TYPE_INVALID;
                }
                return (left_type == SEM_TYPE_DOUBLE ||
                        right_type == SEM_TYPE_DOUBLE) ?
                       SEM_TYPE_DOUBLE : SEM_TYPE_INTEGER;
            }

            if (node->operation == TOK_MOD ||
                node->operation == TOK_AND ||
                node->operation == TOK_OR ||
                node->operation == TOK_XOR) {
                if (!require_integer(context, left_type, left) ||
                    !require_integer(context, right_type, right)) {
                    return SEM_TYPE_INVALID;
                }
                return SEM_TYPE_INTEGER;
            }

            semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_OPERATION,
                          node);
            return SEM_TYPE_INVALID;

        default:
            semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_OPERATION,
                          node);
            return SEM_TYPE_INVALID;
    }
}

static SEMANTIC_LABEL *find_label(SEMANTIC_SCOPE *scope,
                                  int is_numeric,
                                  unsigned long number,
                                  const char *name,
                                  unsigned long name_length)
{
    SEMANTIC_LABEL *label;

    label = scope->labels;
    while (label != (SEMANTIC_LABEL *)0) {
        if (label->is_numeric == is_numeric) {
            if (is_numeric) {
                if (label->number == number) {
                    return label;
                }
            } else if (ascii_equal(label->name, label->name_length,
                                   name, name_length)) {
                return label;
            }
        }
        label = label->next;
    }
    return (SEMANTIC_LABEL *)0;
}

static void collect_labels(SEMANTIC *semantic, SEMANTIC_SCOPE *scope,
                           AST_NODE *node)
{
    AST_NODE *child;
    SEMANTIC_LABEL *label;
    int is_numeric;

    if (node == (AST_NODE *)0 || semantic->error != SEMANTIC_ERROR_NONE) {
        return;
    }
    if (node->type == AST_SUB_DECLARATION ||
        node->type == AST_FUNCTION_DECLARATION) {
        return;
    }

    if (node->type == AST_LABEL) {
        is_numeric = (node->operation != TOK_IDENTIFIER);
        if (find_label(scope, is_numeric, node->number,
                       node->text, node->text_length) !=
            (SEMANTIC_LABEL *)0) {
            semantic_fail(semantic, SEMANTIC_ERROR_DUPLICATE_LABEL, node);
            return;
        }
        label = (SEMANTIC_LABEL *)semantic_alloc(semantic,
                (unsigned long)sizeof(SEMANTIC_LABEL), node);
        if (label == (SEMANTIC_LABEL *)0) {
            return;
        }
        label->name = node->text;
        label->name_length = node->text_length;
        label->number = node->number;
        label->is_numeric = is_numeric;
        label->next = scope->labels;
        scope->labels = label;
    }

    child = node->first_child;
    while (child != (AST_NODE *)0) {
        collect_labels(semantic, scope, child);
        child = child->next;
    }
}

static int validate_branch_target(SEMANTIC_CONTEXT *context,
                                  const AST_NODE *node)
{
    int is_numeric;

    is_numeric = (node->operation != TOK_IDENTIFIER);
    if (find_label(context->scope, is_numeric, node->number,
                   node->text, node->text_length) ==
        (SEMANTIC_LABEL *)0) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_UNDEFINED_LABEL, node);
        return 0;
    }
    return 1;
}

static int validate_channel(SEMANTIC_CONTEXT *context,
                            unsigned long channel,
                            const AST_NODE *node)
{
    if (channel == 0UL || channel > BASIC32_MAX_FILE_CHANNEL) {
        semantic_fail(context->semantic,
                      SEMANTIC_ERROR_INVALID_FILE_CHANNEL, node);
        return 0;
    }
    return 1;
}

static int analyze_global(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *item;
    SEMANTIC_SYMBOL *global_symbol;
    SEMANTIC_SYMBOL *local_symbol;
    SEMANTIC_TYPE inferred_type;

    if (context->scope == context->semantic->global_scope) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_GLOBAL, node);
        return 0;
    }

    item = node->first_child;
    while (item != (AST_NODE *)0 &&
           context->semantic->error == SEMANTIC_ERROR_NONE) {
        if (is_intrinsic_name(item->text, item->text_length)) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_READ_ONLY_BUILTIN, item);
            return 0;
        }
        local_symbol = scope_find_symbol(context->scope,
                                         item->text, item->text_length);
        if (local_symbol != (SEMANTIC_SYMBOL *)0) {
            semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_GLOBAL,
                          item);
            return 0;
        }
        global_symbol = scope_find_symbol(context->semantic->global_scope,
                                          item->text, item->text_length);
        if (global_symbol == (SEMANTIC_SYMBOL *)0) {
            inferred_type = type_from_name(item->text, item->text_length);
            global_symbol = symbol_new(context->semantic,
                            context->semantic->global_scope,
                            item->text, item->text_length, inferred_type,
                            0, 0, item);
            if (global_symbol == (SEMANTIC_SYMBOL *)0) {
                return 0;
            }
        }
        local_symbol = symbol_new(context->semantic, context->scope,
                                  item->text, item->text_length,
                                  global_symbol->type,
                                  global_symbol->is_array, 0, item);
        if (local_symbol == (SEMANTIC_SYMBOL *)0) {
            return 0;
        }
        local_symbol->is_global_alias = 1;
        local_symbol->target = global_symbol;
        item = item->next;
    }
    return context->semantic->error == SEMANTIC_ERROR_NONE;
}

static int analyze_dim(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *item;
    AST_NODE *bound;
    SEMANTIC_SYMBOL *existing;
    SEMANTIC_SYMBOL *symbol;
    SEMANTIC_TYPE type;
    int is_array;

    item = node->first_child;
    while (item != (AST_NODE *)0 &&
           context->semantic->error == SEMANTIC_ERROR_NONE) {
        if (is_intrinsic_name(item->text, item->text_length)) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_READ_ONLY_BUILTIN, item);
            return 0;
        }
        existing = scope_find_symbol(context->scope,
                                     item->text, item->text_length);
        if (existing != (SEMANTIC_SYMBOL *)0) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_DUPLICATE_SYMBOL, item);
            return 0;
        }
        type = type_from_token(item->operation);
        if (type == SEM_TYPE_INVALID) {
            type = type_from_name(item->text, item->text_length);
        }
        is_array = (item->flags & AST_FLAG_ARRAY) != 0;
        if (is_array) {
            context->semantic->arrays_declared = 1;
        }
        symbol = symbol_new(context->semantic, context->scope,
                            item->text, item->text_length, type,
                            is_array, 1, item);
        if (symbol == (SEMANTIC_SYMBOL *)0) {
            return 0;
        }
        if (is_array) {
            bound = item->first_child;
            if (bound == (AST_NODE *)0 ||
                !require_integer(context, analyze_expression(context, bound),
                                bound)) {
                return 0;
            }
        }
        item = item->next;
    }
    return context->semantic->error == SEMANTIC_ERROR_NONE;
}

static int analyze_if(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *condition;
    AST_NODE *then_block;
    AST_NODE *else_block;

    condition = child_at(node, 0UL);
    then_block = child_at(node, 1UL);
    else_block = child_at(node, 2UL);
    if (!require_integer(context, analyze_expression(context, condition),
                         condition)) {
        return 0;
    }
    if (!analyze_block(context, then_block)) {
        return 0;
    }
    if (else_block != (AST_NODE *)0 && !analyze_block(context, else_block)) {
        return 0;
    }
    return 1;
}

static int analyze_for(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    SEMANTIC_SYMBOL *loop_symbol;
    AST_NODE *start;
    AST_NODE *end;
    AST_NODE *step;
    AST_NODE *body;

    loop_symbol = variable_get(context, node->text, node->text_length, 1, node);
    if (loop_symbol == (SEMANTIC_SYMBOL *)0 || loop_symbol->is_array ||
        loop_symbol->type != SEM_TYPE_INTEGER) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_TYPE_MISMATCH, node);
        return 0;
    }
    start = child_at(node, 0UL);
    end = child_at(node, 1UL);
    if (!require_integer(context, analyze_expression(context, start), start) ||
        !require_integer(context, analyze_expression(context, end), end)) {
        return 0;
    }
    body = child_at(node, 2UL);
    if ((node->flags & AST_FLAG_HAS_STEP) != 0) {
        step = body;
        body = (step != (AST_NODE *)0) ? step->next : (AST_NODE *)0;
        if (!require_integer(context, analyze_expression(context, step), step)) {
            return 0;
        }
    }
    context->for_depth++;
    if (!analyze_block(context, body)) {
        context->for_depth--;
        return 0;
    }
    context->for_depth--;
    return 1;
}

static int analyze_while(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *condition;
    AST_NODE *body;

    condition = child_at(node, 0UL);
    body = child_at(node, 1UL);
    if (!require_integer(context, analyze_expression(context, condition),
                         condition)) {
        return 0;
    }
    context->while_depth++;
    if (!analyze_block(context, body)) {
        context->while_depth--;
        return 0;
    }
    context->while_depth--;
    return 1;
}

static int analyze_do(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *body;
    AST_NODE *condition;
    unsigned long first;

    first = 0UL;
    if (node->number != 0UL) {
        condition = child_at(node, 0UL);
        if (!require_integer(context, analyze_expression(context, condition),
                             condition)) {
            return 0;
        }
        first = 1UL;
    }
    body = child_at(node, first);
    condition = child_at(node, first + 1UL);
    context->do_depth++;
    if (!analyze_block(context, body)) {
        context->do_depth--;
        return 0;
    }
    context->do_depth--;
    if (condition != (AST_NODE *)0) {
        if (!require_integer(context, analyze_expression(context, condition),
                             condition)) {
            return 0;
        }
    }
    return 1;
}

static int analyze_select(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *selector;
    AST_NODE *case_node;
    AST_NODE *item;
    AST_NODE *body;
    AST_NODE *first;
    AST_NODE *second;
    SEMANTIC_TYPE selector_type;
    int saw_else;

    selector = node->first_child;
    selector_type = analyze_expression(context, selector);
    if (selector_type == SEM_TYPE_INVALID) {
        return 0;
    }
    case_node = (selector != (AST_NODE *)0) ? selector->next :
                (AST_NODE *)0;
    saw_else = 0;
    while (case_node != (AST_NODE *)0 &&
           context->semantic->error == SEMANTIC_ERROR_NONE) {
        body = case_node->last_child;
        if (body == (AST_NODE *)0 || body->type != AST_BLOCK) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_INVALID_OPERATION, case_node);
            return 0;
        }
        if (saw_else) {
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_INVALID_OPERATION, case_node);
            return 0;
        }
        if ((case_node->flags & AST_FLAG_CASE_ELSE) != 0) {
            saw_else = 1;
            if (case_node->first_child != body) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, case_node);
                return 0;
            }
        } else {
            item = case_node->first_child;
            if (item == body) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, case_node);
                return 0;
            }
            while (item != body) {
                if (item->type == AST_CASE_RANGE) {
                    first = item->first_child;
                    second = (first != (AST_NODE *)0) ? first->next :
                             (AST_NODE *)0;
                    if (first == (AST_NODE *)0 || second == (AST_NODE *)0 ||
                        second->next != (AST_NODE *)0 ||
                        !require_same_type(context, selector_type,
                            analyze_expression(context, first), first) ||
                        !require_same_type(context, selector_type,
                            analyze_expression(context, second), second)) {
                        if (context->semantic->error == SEMANTIC_ERROR_NONE) {
                            semantic_fail(context->semantic,
                                          SEMANTIC_ERROR_INVALID_OPERATION,
                                          item);
                        }
                        return 0;
                    }
                } else if (item->type == AST_CASE_IS) {
                    first = item->first_child;
                    if (first == (AST_NODE *)0 || first->next != (AST_NODE *)0 ||
                        (item->operation != TOK_EQUAL &&
                         item->operation != TOK_NOT_EQUAL &&
                         item->operation != TOK_LESS &&
                         item->operation != TOK_GREATER &&
                         item->operation != TOK_LESS_EQUAL &&
                         item->operation != TOK_GREATER_EQUAL) ||
                        !require_same_type(context, selector_type,
                            analyze_expression(context, first), first)) {
                        if (context->semantic->error == SEMANTIC_ERROR_NONE) {
                            semantic_fail(context->semantic,
                                          SEMANTIC_ERROR_INVALID_OPERATION,
                                          item);
                        }
                        return 0;
                    }
                } else if (!require_same_type(context, selector_type,
                               analyze_expression(context, item), item)) {
                    return 0;
                }
                item = item->next;
            }
        }
        if (!analyze_block(context, body)) {
            return 0;
        }
        case_node = case_node->next;
    }
    return 1;
}

static int analyze_statement(SEMANTIC_CONTEXT *context, AST_NODE *node)
{
    AST_NODE *left;
    AST_NODE *right;
    AST_NODE *item;
    AST_NODE *expression;
    SEMANTIC_TYPE left_type;
    SEMANTIC_TYPE right_type;
    SEMANTIC_SUBPROGRAM *subprogram;

    if (node == (AST_NODE *)0 ||
        context->semantic->error != SEMANTIC_ERROR_NONE) {
        return 0;
    }

    switch (node->type) {
        case AST_BLOCK:
            return analyze_block(context, node);

        case AST_LABEL:
        case AST_REM:
        case AST_RETURN:
        case AST_STOP:
        case AST_END:
        case AST_CLS:
            return 1;

        case AST_DATA:
            item = node->first_child;
            while (item != (AST_NODE *)0) {
                if (item->type != AST_INTEGER_LITERAL &&
                    item->type != AST_FLOAT_LITERAL &&
                    item->type != AST_STRING_LITERAL) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_INVALID_OPERATION, item);
                    return 0;
                }
                if (item->type == AST_INTEGER_LITERAL) {
                    if (((item->flags & AST_FLAG_NEGATIVE) != 0 &&
                         item->number > 2147483648UL) ||
                        ((item->flags & AST_FLAG_NEGATIVE) == 0 &&
                         item->number > 2147483647UL)) {
                        semantic_fail(context->semantic,
                                      SEMANTIC_ERROR_INVALID_INTEGER_LITERAL,
                                      item);
                        return 0;
                    }
                }
                item = item->next;
            }
            return 1;

        case AST_ASSIGN:
            left = child_at(node, 0UL);
            right = child_at(node, 1UL);
            left_type = analyze_lvalue(context, left);
            right_type = analyze_expression(context, right);
            return require_assignable(context, left_type, right_type, node);

        case AST_PRINT:
            if ((node->flags & AST_FLAG_FILE) != 0 &&
                !validate_channel(context, node->number, node)) {
                return 0;
            }
            item = node->first_child;
            while (item != (AST_NODE *)0) {
                expression = item->first_child;
                if (analyze_expression(context, expression) == SEM_TYPE_INVALID) {
                    return 0;
                }
                item = item->next;
            }
            return 1;

        case AST_INPUT:
        case AST_LINE_INPUT:
            if ((node->flags & AST_FLAG_FILE) != 0 &&
                !validate_channel(context, node->number, node)) {
                return 0;
            }
            item = node->first_child;
            while (item != (AST_NODE *)0) {
                left_type = analyze_lvalue(context, item);
                if (left_type == SEM_TYPE_INVALID) {
                    return 0;
                }
                if (node->type == AST_LINE_INPUT &&
                    left_type != SEM_TYPE_STRING) {
                    semantic_fail(context->semantic,
                                  SEMANTIC_ERROR_TYPE_MISMATCH, item);
                    return 0;
                }
                item = item->next;
            }
            return 1;

        case AST_OPTION_BASE:
            if (context->subprogram != (SEMANTIC_SUBPROGRAM *)0 ||
                context->nested_block_depth != 0UL ||
                context->scope != context->semantic->global_scope ||
                context->semantic->option_base_seen ||
                context->semantic->arrays_declared || node->number > 1UL) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, node);
                return 0;
            }
            context->semantic->array_base = node->number;
            context->semantic->option_base_seen = 1;
            return 1;

        case AST_DIM:
            return analyze_dim(context, node);

        case AST_GLOBAL:
            return analyze_global(context, node);

        case AST_IF:
            return analyze_if(context, node);

        case AST_FOR:
            return analyze_for(context, node);

        case AST_WHILE:
            return analyze_while(context, node);

        case AST_DO:
            return analyze_do(context, node);

        case AST_EXIT:
            if ((node->operation == TOK_FOR && context->for_depth == 0UL) ||
                (node->operation == TOK_WHILE && context->while_depth == 0UL) ||
                (node->operation == TOK_DO && context->do_depth == 0UL)) {
                semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_EXIT,
                              node);
                return 0;
            }
            return 1;

        case AST_CALL_STATEMENT:
            subprogram = find_subprogram(context->semantic,
                                         node->text, node->text_length);
            if (subprogram == (SEMANTIC_SUBPROGRAM *)0) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_UNDEFINED_SUBPROGRAM, node);
                return 0;
            }
            if (subprogram->is_function) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_WRONG_SUBPROGRAM_KIND, node);
                return 0;
            }
            return analyze_call_arguments(context, subprogram,
                                          node->first_child, node);

        case AST_GOTO:
        case AST_GOSUB:
            return validate_branch_target(context, node);

        case AST_ON_BRANCH:
            item = node->first_child;
            if (item == (AST_NODE *)0 ||
                !require_integer(context, analyze_expression(context, item),
                                 item)) {
                return 0;
            }
            item = item->next;
            if (item == (AST_NODE *)0) {
                semantic_fail(context->semantic,
                              SEMANTIC_ERROR_INVALID_OPERATION, node);
                return 0;
            }
            while (item != (AST_NODE *)0) {
                if (!validate_branch_target(context, item)) {
                    return 0;
                }
                item = item->next;
            }
            return 1;

        case AST_RANDOMIZE:
            item = node->first_child;
            if (item != (AST_NODE *)0) {
                return require_integer(context,
                    analyze_expression(context, item), item);
            }
            return 1;

        case AST_ON_ERROR_GOTO:
            if ((node->flags & AST_FLAG_DISABLE_ERROR_HANDLER) != 0) {
                return 1;
            }
            return validate_branch_target(context, node);

        case AST_RESUME:
            if (node->text != (const char *)0 &&
                node->operation != TOK_NEXT) {
                return validate_branch_target(context, node);
            }
            return 1;

        case AST_RESTORE:
            if (node->text != (const char *)0) {
                return validate_branch_target(context, node);
            }
            return 1;

        case AST_COLOR:
            left = child_at(node, 0UL);
            right = child_at(node, 1UL);
            return require_integer(context, analyze_expression(context, left), left) &&
                   require_integer(context, analyze_expression(context, right), right);

        case AST_LOCATE:
            left = child_at(node, 0UL);
            right = child_at(node, 1UL);
            return require_integer(context, analyze_expression(context, left), left) &&
                   require_integer(context, analyze_expression(context, right), right);

        case AST_OPEN:
            if (!validate_channel(context, node->number, node)) {
                return 0;
            }
            expression = node->first_child;
            return require_same_type(context, SEM_TYPE_STRING,
                                     analyze_expression(context, expression),
                                     expression);

        case AST_CLOSE:
            item = node->first_child;
            while (item != (AST_NODE *)0) {
                if (item->number == 0UL ||
                    !validate_channel(context, item->number, item)) {
                    return 0;
                }
                item = item->next;
            }
            return 1;

        case AST_GET:
        case AST_PUT:
            if (!validate_channel(context, node->number, node)) {
                return 0;
            }
            left = child_at(node, 0UL);
            if (!require_integer(context, analyze_expression(context, left), left)) {
                return 0;
            }
            right = child_at(node, 1UL);
            if (node->type == AST_GET) {
                return analyze_lvalue(context, right) != SEM_TYPE_INVALID;
            }
            return analyze_expression(context, right) != SEM_TYPE_INVALID;

        case AST_READ:
            item = node->first_child;
            while (item != (AST_NODE *)0) {
                if (analyze_lvalue(context, item) == SEM_TYPE_INVALID) {
                    return 0;
                }
                item = item->next;
            }
            return 1;

        case AST_SUB_DECLARATION:
        case AST_FUNCTION_DECLARATION:
            semantic_fail(context->semantic,
                          SEMANTIC_ERROR_NESTED_SUBPROGRAM, node);
            return 0;

        case AST_SELECT:
            return analyze_select(context, node);

        default:
            semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_OPERATION,
                          node);
            return 0;
    }
}

static int analyze_block(SEMANTIC_CONTEXT *context, AST_NODE *block)
{
    AST_NODE *statement;

    if (block == (AST_NODE *)0 || block->type != AST_BLOCK) {
        semantic_fail(context->semantic, SEMANTIC_ERROR_INVALID_OPERATION,
                      block);
        return 0;
    }
    context->nested_block_depth++;
    statement = block->first_child;
    while (statement != (AST_NODE *)0 &&
           context->semantic->error == SEMANTIC_ERROR_NONE) {
        if (!analyze_statement(context, statement)) {
            context->nested_block_depth--;
            return 0;
        }
        statement = statement->next;
    }
    context->nested_block_depth--;
    return context->semantic->error == SEMANTIC_ERROR_NONE;
}

static int is_intrinsic_name(const char *name, unsigned long length)
{
    static const char *names[] = {
        "LEN", "LEFT$", "RIGHT$", "MID$", "INSTR", "CHR$", "ASC",
        "STR$", "VAL", "SPACE$", "STRING$", "ABS", "SGN", "MIN",
        "MAX", "SQR", "RND", "DATE$", "TIME$", "TIMER", "INKEY$",
        "UCASE$", "LCASE$", "LTRIM$", "RTRIM$", "TRIM$", "REVERSE$",
        "GCD", "LCM", "CLAMP", "ISODD", "ISEVEN", "HEX$", "OCT$",
        "BIN$", "HEXVAL", "OCTVAL", "BINVAL", "EOF", "SCREENWIDTH", "SCREENHEIGHT",
        (const char *)0
    };
    unsigned long i;

    i = 0UL;
    while (names[i] != (const char *)0) {
        if (ascii_equal(name, length, names[i],
                        (unsigned long)strlen(names[i]))) {
            return 1;
        }
        i++;
    }
    return 0;
}

static int register_subprogram(SEMANTIC *semantic, AST_NODE *node)
{
    SEMANTIC_SUBPROGRAM *subprogram;
    SEMANTIC_PARAMETER *descriptor;
    SEMANTIC_SYMBOL *symbol;
    AST_NODE *child;
    SEMANTIC_TYPE type;

    if (is_intrinsic_name(node->text, node->text_length)) {
        semantic_fail(semantic, SEMANTIC_ERROR_DUPLICATE_SYMBOL, node);
        return 0;
    }
    if (find_subprogram(semantic, node->text, node->text_length) !=
        (SEMANTIC_SUBPROGRAM *)0) {
        semantic_fail(semantic, SEMANTIC_ERROR_DUPLICATE_SYMBOL, node);
        return 0;
    }

    subprogram = (SEMANTIC_SUBPROGRAM *)semantic_alloc(semantic,
                 (unsigned long)sizeof(SEMANTIC_SUBPROGRAM), node);
    if (subprogram == (SEMANTIC_SUBPROGRAM *)0) {
        return 0;
    }
    subprogram->name = node->text;
    subprogram->name_length = node->text_length;
    subprogram->is_function = (node->type == AST_FUNCTION_DECLARATION);
    subprogram->return_type = SEM_TYPE_INVALID;
    if (subprogram->is_function) {
        subprogram->return_type = type_from_token(node->operation);
        if (subprogram->return_type == SEM_TYPE_INVALID) {
            subprogram->return_type = type_from_name(node->text,
                                                     node->text_length);
        }
    }
    subprogram->declaration = node;
    subprogram->next = semantic->subprograms;
    semantic->subprograms = subprogram;
    subprogram->scope = scope_new(semantic, subprogram, node);
    if (subprogram->scope == (SEMANTIC_SCOPE *)0) {
        return 0;
    }

    child = node->first_child;
    while (child != (AST_NODE *)0 && child->type == AST_PARAMETER) {
        if (scope_find_symbol(subprogram->scope, child->text,
                              child->text_length) != (SEMANTIC_SYMBOL *)0) {
            semantic_fail(semantic, SEMANTIC_ERROR_DUPLICATE_SYMBOL, child);
            return 0;
        }
        type = type_from_token(child->operation);
        if (type == SEM_TYPE_INVALID) {
            type = type_from_name(child->text, child->text_length);
        }
        descriptor = (SEMANTIC_PARAMETER *)semantic_alloc(semantic,
                     (unsigned long)sizeof(SEMANTIC_PARAMETER), child);
        if (descriptor == (SEMANTIC_PARAMETER *)0) {
            return 0;
        }
        descriptor->name = child->text;
        descriptor->name_length = child->text_length;
        descriptor->type = type;
        descriptor->is_array = (child->flags & AST_FLAG_ARRAY) != 0;
        if (subprogram->last_parameter == (SEMANTIC_PARAMETER *)0) {
            subprogram->parameters = descriptor;
        } else {
            subprogram->last_parameter->next = descriptor;
        }
        subprogram->last_parameter = descriptor;
        subprogram->parameter_count++;

        symbol = symbol_new(semantic, subprogram->scope,
                            child->text, child->text_length, type,
                            descriptor->is_array, 1, child);
        if (symbol == (SEMANTIC_SYMBOL *)0) {
            return 0;
        }
        symbol->is_parameter = 1;
        child = child->next;
    }
    subprogram->body = child;

    if (subprogram->parameter_count != node->number) {
        semantic_fail(semantic, SEMANTIC_ERROR_INVALID_DECLARATION, node);
        return 0;
    }

    if (subprogram->is_function) {
        if (scope_find_symbol(subprogram->scope, node->text,
                              node->text_length) != (SEMANTIC_SYMBOL *)0) {
            semantic_fail(semantic, SEMANTIC_ERROR_DUPLICATE_SYMBOL, node);
            return 0;
        }
        symbol = symbol_new(semantic, subprogram->scope,
                            node->text, node->text_length,
                            subprogram->return_type, 0, 1, node);
        if (symbol == (SEMANTIC_SYMBOL *)0) {
            return 0;
        }
    }
    return 1;
}

static void free_parameter_list(SEMANTIC_PARAMETER *parameter)
{
    SEMANTIC_PARAMETER *next;

    while (parameter != (SEMANTIC_PARAMETER *)0) {
        next = parameter->next;
        b32_memory_free(parameter);
        parameter = next;
    }
}

void semantic_init(SEMANTIC *semantic)
{
    if (semantic != (SEMANTIC *)0) {
        memset(semantic, 0, sizeof(SEMANTIC));
    }
}

int semantic_analyze(SEMANTIC *semantic, AST_NODE *program)
{
    SEMANTIC_CONTEXT context;
    AST_NODE *root_block;
    AST_NODE *statement;
    SEMANTIC_SUBPROGRAM *subprogram;

    if (semantic == (SEMANTIC *)0 || program == (AST_NODE *)0 ||
        program->type != AST_PROGRAM) {
        return 0;
    }
    if (semantic->error != SEMANTIC_ERROR_NONE ||
        semantic->global_scope != (SEMANTIC_SCOPE *)0) {
        return 0;
    }

    semantic->program = program;
    semantic->global_scope = scope_new(semantic, (SEMANTIC_SUBPROGRAM *)0,
                                       program);
    if (semantic->global_scope == (SEMANTIC_SCOPE *)0) {
        return 0;
    }

    root_block = program->first_child;
    if (root_block == (AST_NODE *)0 || root_block->type != AST_BLOCK) {
        semantic_fail(semantic, SEMANTIC_ERROR_INVALID_OPERATION, program);
        return 0;
    }

    /* Register every procedure before analyzing calls (supports recursion
       and calls to declarations appearing later in the source). */
    statement = root_block->first_child;
    while (statement != (AST_NODE *)0 &&
           semantic->error == SEMANTIC_ERROR_NONE) {
        if (statement->type == AST_SUB_DECLARATION ||
            statement->type == AST_FUNCTION_DECLARATION) {
            if (!register_subprogram(semantic, statement)) {
                return 0;
            }
        }
        statement = statement->next;
    }

    collect_labels(semantic, semantic->global_scope, root_block);
    if (semantic->error != SEMANTIC_ERROR_NONE) {
        return 0;
    }

    context.semantic = semantic;
    context.scope = semantic->global_scope;
    context.subprogram = (SEMANTIC_SUBPROGRAM *)0;
    context.for_depth = 0UL;
    context.while_depth = 0UL;
    context.do_depth = 0UL;
    context.nested_block_depth = 0UL;

    /* Main program establishes global variables before procedure bodies. */
    statement = root_block->first_child;
    while (statement != (AST_NODE *)0 &&
           semantic->error == SEMANTIC_ERROR_NONE) {
        if (statement->type != AST_SUB_DECLARATION &&
            statement->type != AST_FUNCTION_DECLARATION) {
            if (!analyze_statement(&context, statement)) {
                return 0;
            }
        }
        statement = statement->next;
    }

    subprogram = semantic->subprograms;
    while (subprogram != (SEMANTIC_SUBPROGRAM *)0 &&
           semantic->error == SEMANTIC_ERROR_NONE) {
        context.scope = subprogram->scope;
        context.subprogram = subprogram;
        context.for_depth = 0UL;
        context.while_depth = 0UL;
        context.do_depth = 0UL;
        context.nested_block_depth = 0UL;
        collect_labels(semantic, context.scope, subprogram->body);
        if (semantic->error != SEMANTIC_ERROR_NONE) {
            return 0;
        }
        if (!analyze_block(&context, subprogram->body)) {
            return 0;
        }
        subprogram = subprogram->next;
    }

    semantic->current_scope = semantic->global_scope;
    return semantic->error == SEMANTIC_ERROR_NONE;
}

void semantic_destroy(SEMANTIC *semantic)
{
    SEMANTIC_SCOPE *scope;
    SEMANTIC_SCOPE *next_scope;
    SEMANTIC_SYMBOL *symbol;
    SEMANTIC_SYMBOL *next_symbol;
    SEMANTIC_LABEL *label;
    SEMANTIC_LABEL *next_label;
    SEMANTIC_SUBPROGRAM *subprogram;
    SEMANTIC_SUBPROGRAM *next_subprogram;

    if (semantic == (SEMANTIC *)0) {
        return;
    }

    scope = semantic->all_scopes;
    while (scope != (SEMANTIC_SCOPE *)0) {
        next_scope = scope->next_all;
        symbol = scope->symbols;
        while (symbol != (SEMANTIC_SYMBOL *)0) {
            next_symbol = symbol->next;
            b32_memory_free(symbol);
            symbol = next_symbol;
        }
        label = scope->labels;
        while (label != (SEMANTIC_LABEL *)0) {
            next_label = label->next;
            b32_memory_free(label);
            label = next_label;
        }
        b32_memory_free(scope);
        scope = next_scope;
    }

    subprogram = semantic->subprograms;
    while (subprogram != (SEMANTIC_SUBPROGRAM *)0) {
        next_subprogram = subprogram->next;
        free_parameter_list(subprogram->parameters);
        b32_memory_free(subprogram);
        subprogram = next_subprogram;
    }
    memset(semantic, 0, sizeof(SEMANTIC));
}

const char *semantic_error_string(SEMANTIC_ERROR error)
{
    switch (error) {
        case SEMANTIC_ERROR_NONE: return "no semantic error";
        case SEMANTIC_ERROR_OUT_OF_MEMORY: return "out of memory";
        case SEMANTIC_ERROR_DUPLICATE_SYMBOL: return "duplicate symbol";
        case SEMANTIC_ERROR_TYPE_MISMATCH: return "type mismatch";
        case SEMANTIC_ERROR_UNDECLARED_ARRAY: return "undeclared array";
        case SEMANTIC_ERROR_NOT_ARRAY: return "not an array";
        case SEMANTIC_ERROR_UNDEFINED_SUBPROGRAM: return "undefined subprogram";
        case SEMANTIC_ERROR_WRONG_SUBPROGRAM_KIND: return "wrong subprogram kind";
        case SEMANTIC_ERROR_ARGUMENT_COUNT: return "wrong argument count";
        case SEMANTIC_ERROR_ARGUMENT_TYPE: return "wrong argument type";
        case SEMANTIC_ERROR_DUPLICATE_LABEL: return "duplicate label";
        case SEMANTIC_ERROR_UNDEFINED_LABEL: return "undefined label";
        case SEMANTIC_ERROR_INVALID_EXIT: return "EXIT outside matching loop";
        case SEMANTIC_ERROR_INVALID_GLOBAL: return "invalid GLOBAL declaration";
        case SEMANTIC_ERROR_INVALID_DECLARATION: return "invalid declaration";
        case SEMANTIC_ERROR_INVALID_FILE_CHANNEL: return "invalid file channel";
        case SEMANTIC_ERROR_INVALID_INTEGER_LITERAL: return "integer literal out of range";
        case SEMANTIC_ERROR_INVALID_OPERATION: return "invalid semantic operation";
        case SEMANTIC_ERROR_NESTED_SUBPROGRAM: return "nested SUB/FUNCTION is not allowed";
        case SEMANTIC_ERROR_READ_ONLY_BUILTIN: return "built-in error variable is read-only";
        case SEMANTIC_ERROR_INVALID_FLOAT_LITERAL: return "invalid floating-point literal";
        default: return "unknown semantic error";
    }
}

const char *semantic_type_name(SEMANTIC_TYPE type)
{
    switch (type) {
        case SEM_TYPE_INTEGER: return "INTEGER";
        case SEM_TYPE_DOUBLE: return "DOUBLE";
        case SEM_TYPE_STRING: return "STRING";
        default: return "INVALID";
    }
}

int semantic_lookup_global(const SEMANTIC *semantic,
                           const char *name,
                           unsigned long name_length,
                           SEMANTIC_TYPE *type,
                           int *is_array)
{
    SEMANTIC_SYMBOL *symbol;

    if (semantic == (const SEMANTIC *)0 ||
        semantic->global_scope == (SEMANTIC_SCOPE *)0 ||
        name == (const char *)0) {
        return 0;
    }
    symbol = scope_find_symbol(semantic->global_scope, name, name_length);
    if (symbol == (SEMANTIC_SYMBOL *)0) {
        return 0;
    }
    if (type != (SEMANTIC_TYPE *)0) {
        *type = symbol->type;
    }
    if (is_array != (int *)0) {
        *is_array = symbol->is_array;
    }
    return 1;
}
