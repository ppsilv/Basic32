#ifndef BASIC32_CODEGEN_H
#define BASIC32_CODEGEN_H

#include "parser.h"

/*
 * BASIC-32 bytecode generator interface (ANSI C89).
 *
 * All instruction text is owned by CODEGEN and remains valid until
 * codegen_destroy(). The AST/source may therefore be released after a
 * successful code generation pass.
 */

typedef enum {
    BC_NOP = 0,
    BC_STATEMENT_BEGIN,
    BC_STATEMENT_END,
    BC_HALT,
    BC_STOP,

    BC_PUSH_I32,
    BC_PUSH_STRING,
    BC_LOAD_VARIABLE,
    BC_STORE_VARIABLE,
    BC_LOAD_ARRAY,
    BC_STORE_ARRAY,
    BC_PUSH_ARRAY_REFERENCE,
    BC_DECLARE_SCALAR,
    BC_DECLARE_ARRAY,
    BC_LOAD_TEMPORARY,
    BC_STORE_TEMPORARY,

    BC_POP,
    BC_DUPLICATE,
    BC_SWAP,

    BC_ADD,
    BC_SUBTRACT,
    BC_MULTIPLY,
    BC_DIVIDE,
    BC_MODULO,
    BC_POWER,
    BC_NEGATE,
    BC_LOGICAL_NOT,
    BC_LOGICAL_AND,
    BC_LOGICAL_OR,
    BC_LOGICAL_XOR,
    BC_EQUAL,
    BC_NOT_EQUAL,
    BC_LESS,
    BC_GREATER,
    BC_LESS_EQUAL,
    BC_GREATER_EQUAL,

    BC_JUMP,
    BC_JUMP_IF_FALSE,
    BC_JUMP_IF_TRUE,
    BC_GOSUB,
    BC_RETURN_GOSUB,
    BC_RETURN_CONTEXT,
    BC_RETURN_SUB,
    BC_RETURN_FUNCTION,
    BC_CALL_SUB,
    BC_CALL_FUNCTION,

    BC_PRINT_VALUE,
    BC_PRINT_NEWLINE,
    BC_INPUT_VALUE,
    BC_CLEAR_SCREEN,
    BC_LOCATE,

    BC_OPEN_FILE,
    BC_CLOSE_FILE,
    BC_GET_VALUE,
    BC_PUT_VALUE,
    BC_EOF_FILE,

    BC_SET_ERROR_HANDLER,
    BC_LOAD_ERR,
    BC_LOAD_ERR_STRING,
    BC_RESUME,
    BC_RESUME_NEXT,
    BC_RESUME_TO,

    BC_SET_COLOR,
    BC_SCREEN_WIDTH,
    BC_SCREEN_HEIGHT,
    BC_CALL_INTRINSIC,
    BC_READ_DATA,
    BC_RESTORE_DATA,
    BC_RANDOMIZE,
    BC_PUSH_F64
} B32_OPCODE;

typedef enum {
    B32_INTR_LEN = 1,
    B32_INTR_LEFT,
    B32_INTR_RIGHT,
    B32_INTR_MID,
    B32_INTR_INSTR,
    B32_INTR_CHR,
    B32_INTR_ASC,
    B32_INTR_STR,
    B32_INTR_VAL,
    B32_INTR_SPACE,
    B32_INTR_STRING,
    B32_INTR_ABS,
    B32_INTR_SGN,
    B32_INTR_MIN,
    B32_INTR_MAX,
    B32_INTR_SQR,
    B32_INTR_RND,
    B32_INTR_DATE,
    B32_INTR_TIME,
    B32_INTR_TIMER,
    B32_INTR_INKEY,
    B32_INTR_UCASE,
    B32_INTR_LCASE,
    B32_INTR_LTRIM,
    B32_INTR_RTRIM,
    B32_INTR_TRIM,
    B32_INTR_REVERSE,
    B32_INTR_GCD,
    B32_INTR_LCM,
    B32_INTR_CLAMP,
    B32_INTR_ISODD,
    B32_INTR_ISEVEN,
    B32_INTR_HEX,
    B32_INTR_OCT,
    B32_INTR_BIN,
    B32_INTR_HEXVAL,
    B32_INTR_OCTVAL,
    B32_INTR_BINVAL
} B32_INTRINSIC;

typedef enum {
    B32_STORAGE_GLOBAL = 0,
    B32_STORAGE_LOCAL = 1
} B32_STORAGE_CLASS;

typedef enum {
    B32_TYPE_INTEGER = 1,
    B32_TYPE_STRING = 2,
    B32_TYPE_DYNAMIC = 3,
    B32_TYPE_ARRAY_REFERENCE = 4,
    B32_TYPE_DOUBLE = 5
} B32_VALUE_TYPE;

#define B32_INPUT_TYPE_MASK       0x00FFUL
#define B32_INPUT_HAS_PROMPT      0x0100UL
#define B32_INPUT_FROM_FILE       0x0200UL
#define B32_INPUT_LINE_MODE       0x0400UL
#define B32_INPUT_BEGIN           0x0800UL
#define B32_INPUT_END             0x1000UL
#define B32_PRINT_TO_FILE         0x0100UL

typedef enum {
    B32_SEPARATOR_NONE = 0,
    B32_SEPARATOR_COMMA = 1,
    B32_SEPARATOR_SEMICOLON = 2
} B32_PRINT_SEPARATOR;

typedef struct {
    B32_VALUE_TYPE type;
    long integer;
    char *text;
    unsigned long text_length;
    unsigned long line;
} B32_DATA_ITEM;

typedef struct {
    B32_OPCODE opcode;
    long integer;
    unsigned long operand;
    unsigned long auxiliary;
    char *text;
    unsigned long text_length;
    unsigned long line;
    unsigned long column;
    unsigned long statement_id;
} B32_INSTRUCTION;

typedef struct {
    char *name;
    unsigned long name_length;
    B32_VALUE_TYPE type;
    int is_array;
} B32_PARAMETER_INFO;

typedef struct {
    char *name;
    unsigned long name_length;
    unsigned long entry;
    unsigned long parameter_count;
    unsigned long temporary_count;
    int is_function;
    B32_VALUE_TYPE return_type;
    B32_PARAMETER_INFO *parameters;
} B32_PROCEDURE_INFO;

typedef struct {
    B32_INSTRUCTION *instructions;
    unsigned long instruction_count;
    unsigned long instruction_capacity;
    B32_PROCEDURE_INFO *procedures;
    unsigned long procedure_count;
    unsigned long procedure_capacity;
    unsigned long main_temporary_count;
    B32_DATA_ITEM *data_items;
    unsigned long data_count;
    unsigned long data_capacity;
} B32_BYTECODE;

typedef enum {
    CODEGEN_ERROR_NONE = 0,
    CODEGEN_ERROR_OUT_OF_MEMORY,
    CODEGEN_ERROR_INVALID_AST,
    CODEGEN_ERROR_UNSUPPORTED_NODE,
    CODEGEN_ERROR_UNDEFINED_PROCEDURE,
    CODEGEN_ERROR_UNDEFINED_LABEL,
    CODEGEN_ERROR_DUPLICATE_LABEL,
    CODEGEN_ERROR_INVALID_CONTROL_FLOW
} CODEGEN_ERROR;

typedef struct {
    B32_BYTECODE bytecode;
    CODEGEN_ERROR error;
    unsigned long error_line;
    unsigned long error_column;
} CODEGEN;

void codegen_init(CODEGEN *codegen);
int codegen_generate(CODEGEN *codegen, const AST_NODE *program);
void codegen_destroy(CODEGEN *codegen);
const char *codegen_error_string(CODEGEN_ERROR error);
const char *b32_opcode_name(B32_OPCODE opcode);

#endif
