#ifndef BASIC32_SEMANTIC_H
#define BASIC32_SEMANTIC_H

#include "parser.h"

/* BASIC-32 static semantic analysis interface (ANSI C89). */

typedef enum {
    SEM_TYPE_INVALID = 0,
    SEM_TYPE_INTEGER,
    SEM_TYPE_DOUBLE,
    SEM_TYPE_STRING
} SEMANTIC_TYPE;

typedef enum {
    SEMANTIC_ERROR_NONE = 0,
    SEMANTIC_ERROR_OUT_OF_MEMORY,
    SEMANTIC_ERROR_DUPLICATE_SYMBOL,
    SEMANTIC_ERROR_TYPE_MISMATCH,
    SEMANTIC_ERROR_UNDECLARED_ARRAY,
    SEMANTIC_ERROR_NOT_ARRAY,
    SEMANTIC_ERROR_UNDEFINED_SUBPROGRAM,
    SEMANTIC_ERROR_WRONG_SUBPROGRAM_KIND,
    SEMANTIC_ERROR_ARGUMENT_COUNT,
    SEMANTIC_ERROR_ARGUMENT_TYPE,
    SEMANTIC_ERROR_DUPLICATE_LABEL,
    SEMANTIC_ERROR_UNDEFINED_LABEL,
    SEMANTIC_ERROR_INVALID_EXIT,
    SEMANTIC_ERROR_INVALID_GLOBAL,
    SEMANTIC_ERROR_INVALID_DECLARATION,
    SEMANTIC_ERROR_INVALID_FILE_CHANNEL,
    SEMANTIC_ERROR_INVALID_INTEGER_LITERAL,
    SEMANTIC_ERROR_INVALID_OPERATION,
    SEMANTIC_ERROR_NESTED_SUBPROGRAM,
    SEMANTIC_ERROR_READ_ONLY_BUILTIN,
    SEMANTIC_ERROR_INVALID_FLOAT_LITERAL
} SEMANTIC_ERROR;

typedef struct SEMANTIC_SCOPE SEMANTIC_SCOPE;
typedef struct SEMANTIC_SYMBOL SEMANTIC_SYMBOL;
typedef struct SEMANTIC_SUBPROGRAM SEMANTIC_SUBPROGRAM;
typedef struct SEMANTIC_LABEL SEMANTIC_LABEL;

typedef struct {
    AST_NODE *program;
    SEMANTIC_SCOPE *global_scope;
    SEMANTIC_SCOPE *current_scope;
    SEMANTIC_SCOPE *all_scopes;
    SEMANTIC_SUBPROGRAM *subprograms;
    unsigned long array_base;
    int option_base_seen;
    int arrays_declared;
    SEMANTIC_ERROR error;
    unsigned long error_line;
    unsigned long error_column;
} SEMANTIC;

void semantic_init(SEMANTIC *semantic);
int semantic_analyze(SEMANTIC *semantic, AST_NODE *program);
void semantic_destroy(SEMANTIC *semantic);

const char *semantic_error_string(SEMANTIC_ERROR error);
const char *semantic_type_name(SEMANTIC_TYPE type);

/* Query the inferred/declared type of a global variable after analysis. */
int semantic_lookup_global(const SEMANTIC *semantic,
                           const char *name,
                           unsigned long name_length,
                           SEMANTIC_TYPE *type,
                           int *is_array);

#endif
