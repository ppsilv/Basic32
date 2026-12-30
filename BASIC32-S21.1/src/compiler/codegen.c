#include "codegen.h"

#include "memory.h"

#include <string.h>

#define B32_NO_PROCEDURE ((unsigned long)0xFFFFFFFFUL)

typedef struct B32_LABEL_ENTRY B32_LABEL_ENTRY;
typedef struct B32_PATCH_ENTRY B32_PATCH_ENTRY;
typedef struct B32_LOOP_CONTEXT B32_LOOP_CONTEXT;
typedef struct B32_DATA_LABEL_ENTRY B32_DATA_LABEL_ENTRY;

struct B32_LABEL_ENTRY {
    unsigned long procedure_index;
    int numeric;
    unsigned long number;
    const char *name;
    unsigned long name_length;
    unsigned long address;
    B32_LABEL_ENTRY *next;
};

struct B32_PATCH_ENTRY {
    unsigned long procedure_index;
    unsigned long instruction_index;
    int numeric;
    unsigned long number;
    const char *name;
    unsigned long name_length;
    unsigned long line;
    unsigned long column;
    B32_PATCH_ENTRY *next;
};

struct B32_DATA_LABEL_ENTRY {
    unsigned long procedure_index;
    int numeric;
    unsigned long number;
    const char *name;
    unsigned long name_length;
    unsigned long data_index;
    B32_DATA_LABEL_ENTRY *next;
};

struct B32_LOOP_CONTEXT {
    AST_NODE_TYPE type;
    unsigned long *breaks;
    unsigned long break_count;
    unsigned long break_capacity;
    B32_LOOP_CONTEXT *previous;
};

typedef struct {
    CODEGEN *owner;
    unsigned long current_procedure;
    B32_LOOP_CONTEXT *loops;
    B32_LABEL_ENTRY *labels;
    B32_PATCH_ENTRY *patches;
    B32_DATA_LABEL_ENTRY *data_labels;
    unsigned long next_temporary;
    unsigned long current_statement_id;
    unsigned long next_statement_id;
    unsigned long array_base;
    const AST_NODE *active_procedure_body;
} CODEGEN_CONTEXT;

static void codegen_fail(CODEGEN_CONTEXT *context, CODEGEN_ERROR error,
                         const AST_NODE *node)
{
    CODEGEN *codegen;

    codegen = context->owner;
    if (codegen->error != CODEGEN_ERROR_NONE) {
        return;
    }
    codegen->error = error;
    if (node != (const AST_NODE *)0) {
        codegen->error_line = node->line;
        codegen->error_column = node->column;
    }
}

static char *copy_text(const char *text, unsigned long length)
{
    char *copy;

    copy = (char *)b32_memory_alloc(length + 1UL);
    if (copy == (char *)0) {
        return (char *)0;
    }
    if (length > 0UL) {
        memcpy(copy, text, (size_t)length);
    }
    copy[length] = '\0';
    return copy;
}

static int reserve_instructions(CODEGEN_CONTEXT *context,
                                unsigned long additional)
{
    B32_BYTECODE *bytecode;
    B32_INSTRUCTION *items;
    unsigned long needed;
    unsigned long capacity;

    bytecode = &context->owner->bytecode;
    if (additional > 0xFFFFFFFFUL - bytecode->instruction_count) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    needed = bytecode->instruction_count + additional;
    if (needed <= bytecode->instruction_capacity) {
        return 1;
    }
    capacity = (bytecode->instruction_capacity == 0UL) ? 64UL :
               bytecode->instruction_capacity;
    while (capacity < needed) {
        if (capacity > 0x7FFFFFFFUL) {
            capacity = needed;
            break;
        }
        capacity *= 2UL;
    }
    if (capacity > (unsigned long)(~0UL) /
                   (unsigned long)sizeof(B32_INSTRUCTION)) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    items = (B32_INSTRUCTION *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_INSTRUCTION));
    if (items == (B32_INSTRUCTION *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    if (bytecode->instruction_count > 0UL) {
        memcpy(items, bytecode->instructions,
               (size_t)(bytecode->instruction_count *
                        (unsigned long)sizeof(B32_INSTRUCTION)));
    }
    b32_memory_free(bytecode->instructions);
    bytecode->instructions = items;
    bytecode->instruction_capacity = capacity;
    return 1;
}

static unsigned long emit(CODEGEN_CONTEXT *context, B32_OPCODE opcode,
                          const AST_NODE *node, long integer,
                          unsigned long operand, unsigned long auxiliary,
                          const char *text, unsigned long text_length)
{
    B32_BYTECODE *bytecode;
    B32_INSTRUCTION *instruction;
    unsigned long index;

    if (!reserve_instructions(context, 1UL)) {
        return 0UL;
    }
    bytecode = &context->owner->bytecode;
    index = bytecode->instruction_count++;
    instruction = &bytecode->instructions[index];
    memset(instruction, 0, sizeof(B32_INSTRUCTION));
    instruction->opcode = opcode;
    instruction->integer = integer;
    instruction->operand = operand;
    instruction->auxiliary = auxiliary;
    instruction->line = (node != (const AST_NODE *)0) ? node->line : 0UL;
    instruction->column = (node != (const AST_NODE *)0) ? node->column : 0UL;
    if (text != (const char *)0) {
        instruction->text = copy_text(text, text_length);
        if (instruction->text == (char *)0) {
            bytecode->instruction_count--;
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0UL;
        }
        instruction->text_length = text_length;
    }
    return index;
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

static B32_VALUE_TYPE type_from_name(const char *name,
                                     unsigned long name_length)
{
    if (name != (const char *)0 && name_length > 0UL &&
        name[name_length - 1UL] == '$') {
        return B32_TYPE_STRING;
    }
    return B32_TYPE_INTEGER;
}

static B32_VALUE_TYPE type_from_token(TOKEN_TYPE token,
                                      const char *name,
                                      unsigned long name_length)
{
    if (token == TOK_STRING) {
        return B32_TYPE_STRING;
    }
    if (token == TOK_DOUBLE) {
        return B32_TYPE_DOUBLE;
    }
    if (token == TOK_INTEGER) {
        return B32_TYPE_INTEGER;
    }
    return type_from_name(name, name_length);
}

static unsigned long current_temporary(CODEGEN_CONTEXT *context)
{
    unsigned long result;

    result = context->next_temporary++;
    if (context->current_procedure == B32_NO_PROCEDURE) {
        context->owner->bytecode.main_temporary_count =
            context->next_temporary;
    } else if (context->current_procedure <
               context->owner->bytecode.procedure_count) {
        context->owner->bytecode.procedures[
            context->current_procedure].temporary_count =
            context->next_temporary;
    }
    return result;
}

static int procedure_find(const B32_BYTECODE *bytecode,
                          const char *name, unsigned long name_length,
                          unsigned long *index)
{
    unsigned long i;

    for (i = 0UL; i < bytecode->procedure_count; i++) {
        if (ascii_equal(bytecode->procedures[i].name,
                        bytecode->procedures[i].name_length,
                        name, name_length)) {
            if (index != (unsigned long *)0) {
                *index = i;
            }
            return 1;
        }
    }
    return 0;
}

static int is_global_alias_in_node(const AST_NODE *node,
                                   const char *name,
                                   unsigned long name_length)
{
    const AST_NODE *child;

    if (node == (const AST_NODE *)0) {
        return 0;
    }
    if (node->type == AST_GLOBAL) {
        child = node->first_child;
        while (child != (const AST_NODE *)0) {
            if (ascii_equal(child->text, child->text_length,
                            name, name_length)) {
                return 1;
            }
            child = child->next;
        }
    }
    child = node->first_child;
    while (child != (const AST_NODE *)0) {
        if (is_global_alias_in_node(child, name, name_length)) {
            return 1;
        }
        child = child->next;
    }
    return 0;
}

static B32_INTRINSIC intrinsic_from_name(const char *name,
                                          unsigned long length)
{
    if (ascii_equal(name, length, "LEN", 3UL)) return B32_INTR_LEN;
    if (ascii_equal(name, length, "LEFT$", 5UL)) return B32_INTR_LEFT;
    if (ascii_equal(name, length, "RIGHT$", 6UL)) return B32_INTR_RIGHT;
    if (ascii_equal(name, length, "MID$", 4UL)) return B32_INTR_MID;
    if (ascii_equal(name, length, "INSTR", 5UL)) return B32_INTR_INSTR;
    if (ascii_equal(name, length, "CHR$", 4UL)) return B32_INTR_CHR;
    if (ascii_equal(name, length, "ASC", 3UL)) return B32_INTR_ASC;
    if (ascii_equal(name, length, "STR$", 4UL)) return B32_INTR_STR;
    if (ascii_equal(name, length, "VAL", 3UL)) return B32_INTR_VAL;
    if (ascii_equal(name, length, "SPACE$", 6UL)) return B32_INTR_SPACE;
    if (ascii_equal(name, length, "STRING$", 7UL)) return B32_INTR_STRING;
    if (ascii_equal(name, length, "ABS", 3UL)) return B32_INTR_ABS;
    if (ascii_equal(name, length, "SGN", 3UL)) return B32_INTR_SGN;
    if (ascii_equal(name, length, "MIN", 3UL)) return B32_INTR_MIN;
    if (ascii_equal(name, length, "MAX", 3UL)) return B32_INTR_MAX;
    if (ascii_equal(name, length, "SQR", 3UL)) return B32_INTR_SQR;
    if (ascii_equal(name, length, "RND", 3UL)) return B32_INTR_RND;
    if (ascii_equal(name, length, "DATE$", 5UL)) return B32_INTR_DATE;
    if (ascii_equal(name, length, "TIME$", 5UL)) return B32_INTR_TIME;
    if (ascii_equal(name, length, "TIMER", 5UL)) return B32_INTR_TIMER;
    if (ascii_equal(name, length, "INKEY$", 6UL)) return B32_INTR_INKEY;
    if (ascii_equal(name, length, "UCASE$", 6UL)) return B32_INTR_UCASE;
    if (ascii_equal(name, length, "LCASE$", 6UL)) return B32_INTR_LCASE;
    if (ascii_equal(name, length, "LTRIM$", 6UL)) return B32_INTR_LTRIM;
    if (ascii_equal(name, length, "RTRIM$", 6UL)) return B32_INTR_RTRIM;
    if (ascii_equal(name, length, "TRIM$", 5UL)) return B32_INTR_TRIM;
    if (ascii_equal(name, length, "REVERSE$", 8UL)) return B32_INTR_REVERSE;
    if (ascii_equal(name, length, "GCD", 3UL)) return B32_INTR_GCD;
    if (ascii_equal(name, length, "LCM", 3UL)) return B32_INTR_LCM;
    if (ascii_equal(name, length, "CLAMP", 5UL)) return B32_INTR_CLAMP;
    if (ascii_equal(name, length, "ISODD", 5UL)) return B32_INTR_ISODD;
    if (ascii_equal(name, length, "ISEVEN", 6UL)) return B32_INTR_ISEVEN;
    if (ascii_equal(name, length, "HEX$", 4UL)) return B32_INTR_HEX;
    if (ascii_equal(name, length, "OCT$", 4UL)) return B32_INTR_OCT;
    if (ascii_equal(name, length, "BIN$", 4UL)) return B32_INTR_BIN;
    if (ascii_equal(name, length, "HEXVAL", 6UL)) return B32_INTR_HEXVAL;
    if (ascii_equal(name, length, "OCTVAL", 6UL)) return B32_INTR_OCTVAL;
    if (ascii_equal(name, length, "BINVAL", 6UL)) return B32_INTR_BINVAL;
    return (B32_INTRINSIC)0;
}

static unsigned long count_expression_arguments(const AST_NODE *argument)
{
    unsigned long count;

    count = 0UL;
    while (argument != (const AST_NODE *)0) {
        count++;
        argument = argument->next;
    }
    return count;
}

static B32_STORAGE_CLASS actual_storage_for_name(CODEGEN_CONTEXT *context,
                                                 const char *name,
                                                 unsigned long name_length)
{
    if (context->current_procedure == B32_NO_PROCEDURE) {
        return B32_STORAGE_GLOBAL;
    }
    if (is_global_alias_in_node(context->active_procedure_body,
                                 name, name_length)) {
        return B32_STORAGE_GLOBAL;
    }
    return B32_STORAGE_LOCAL;
}

static int add_procedure(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    B32_BYTECODE *bytecode;
    B32_PROCEDURE_INFO *procedures;
    B32_PROCEDURE_INFO *procedure;
    const AST_NODE *parameter;
    unsigned long count;
    unsigned long capacity;

    bytecode = &context->owner->bytecode;
    if (procedure_find(bytecode, node->text, node->text_length,
                       (unsigned long *)0)) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    if (bytecode->procedure_count == bytecode->procedure_capacity) {
        capacity = (bytecode->procedure_capacity == 0UL) ? 8UL :
                   bytecode->procedure_capacity * 2UL;
        if (capacity > (unsigned long)(~0UL) /
                       (unsigned long)sizeof(B32_PROCEDURE_INFO)) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
        procedures = (B32_PROCEDURE_INFO *)b32_memory_alloc(
            capacity * (unsigned long)sizeof(B32_PROCEDURE_INFO));
        if (procedures == (B32_PROCEDURE_INFO *)0) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
        memset(procedures, 0,
               (size_t)(capacity * sizeof(B32_PROCEDURE_INFO)));
        if (bytecode->procedure_count > 0UL) {
            memcpy(procedures, bytecode->procedures,
                   (size_t)(bytecode->procedure_count *
                            sizeof(B32_PROCEDURE_INFO)));
        }
        b32_memory_free(bytecode->procedures);
        bytecode->procedures = procedures;
        bytecode->procedure_capacity = capacity;
    }
    procedure = &bytecode->procedures[bytecode->procedure_count];
    memset(procedure, 0, sizeof(B32_PROCEDURE_INFO));
    bytecode->procedure_count++;
    procedure->name = copy_text(node->text, node->text_length);
    if (procedure->name == (char *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
        return 0;
    }
    procedure->name_length = node->text_length;
    procedure->is_function = (node->type == AST_FUNCTION_DECLARATION);
    procedure->return_type = procedure->is_function ?
        type_from_token(node->operation, node->text, node->text_length) :
        B32_TYPE_DYNAMIC;
    procedure->parameter_count = node->number;
    count = node->number;
    if (count > 0UL) {
        procedure->parameters = (B32_PARAMETER_INFO *)b32_memory_alloc(
            count * (unsigned long)sizeof(B32_PARAMETER_INFO));
        if (procedure->parameters == (B32_PARAMETER_INFO *)0) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
        memset(procedure->parameters, 0,
               (size_t)(count * sizeof(B32_PARAMETER_INFO)));
        parameter = node->first_child;
        while (parameter != (const AST_NODE *)0 && count > 0UL) {
            if (parameter->type == AST_PARAMETER) {
                procedure->parameters[
                    procedure->parameter_count - count].name =
                    copy_text(parameter->text, parameter->text_length);
                if (procedure->parameters[
                    procedure->parameter_count - count].name == (char *)0) {
                    codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                                 parameter);
                    return 0;
                }
                procedure->parameters[
                    procedure->parameter_count - count].name_length =
                    parameter->text_length;
                procedure->parameters[
                    procedure->parameter_count - count].type =
                    type_from_token(parameter->operation, parameter->text,
                                    parameter->text_length);
                procedure->parameters[
                    procedure->parameter_count - count].is_array =
                    ((parameter->flags & AST_FLAG_ARRAY) != 0);
                count--;
            }
            parameter = parameter->next;
        }
    }
    return 1;
}

#define B32_MAX_DATA_ITEMS 1000000UL
#define B32_I32_MAX_VALUE 2147483647UL
#define B32_I32_MIN_MAGNITUDE 2147483648UL

static int reserve_data_items(CODEGEN_CONTEXT *context,
                              unsigned long additional)
{
    B32_BYTECODE *bytecode;
    B32_DATA_ITEM *items;
    unsigned long needed;
    unsigned long capacity;

    bytecode = &context->owner->bytecode;
    if (additional > B32_MAX_DATA_ITEMS - bytecode->data_count) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    needed = bytecode->data_count + additional;
    if (needed <= bytecode->data_capacity) {
        return 1;
    }
    capacity = (bytecode->data_capacity == 0UL) ? 16UL :
               bytecode->data_capacity;
    while (capacity < needed) {
        if (capacity > B32_MAX_DATA_ITEMS / 2UL) {
            capacity = B32_MAX_DATA_ITEMS;
            break;
        }
        capacity *= 2UL;
    }
    if (capacity < needed || capacity > (unsigned long)(~0UL) /
        (unsigned long)sizeof(B32_DATA_ITEM)) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    items = (B32_DATA_ITEM *)b32_memory_alloc(
        capacity * (unsigned long)sizeof(B32_DATA_ITEM));
    if (items == (B32_DATA_ITEM *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                     (const AST_NODE *)0);
        return 0;
    }
    memset(items, 0, (size_t)(capacity * sizeof(B32_DATA_ITEM)));
    if (bytecode->data_count > 0UL) {
        memcpy(items, bytecode->data_items,
               (size_t)(bytecode->data_count * sizeof(B32_DATA_ITEM)));
    }
    b32_memory_free(bytecode->data_items);
    bytecode->data_items = items;
    bytecode->data_capacity = capacity;
    return 1;
}

static int decode_data_string(const AST_NODE *node, char **text,
                              unsigned long *length)
{
    char *result;
    unsigned long source_index;
    unsigned long output_length;
    unsigned long maximum;

    *text = (char *)0;
    *length = 0UL;
    if (node->text == (const char *)0 || node->text_length < 2UL ||
        node->text[0] != '"' ||
        node->text[node->text_length - 1UL] != '"') {
        return 0;
    }
    maximum = node->text_length - 2UL;
    result = (char *)b32_memory_alloc(maximum + 1UL);
    if (result == (char *)0) {
        return 0;
    }
    output_length = 0UL;
    source_index = 1UL;
    while (source_index < node->text_length - 1UL) {
        if (node->text[source_index] == '"') {
            if (source_index + 1UL >= node->text_length - 1UL ||
                node->text[source_index + 1UL] != '"') {
                b32_memory_free(result);
                return 0;
            }
            source_index++;
        }
        result[output_length++] = node->text[source_index++];
    }
    result[output_length] = '\0';
    *text = result;
    *length = output_length;
    return 1;
}

static int append_data_item(CODEGEN_CONTEXT *context,
                            const AST_NODE *node)
{
    B32_DATA_ITEM *item;
    unsigned long magnitude;

    if (node->type != AST_INTEGER_LITERAL &&
        node->type != AST_FLOAT_LITERAL &&
        node->type != AST_STRING_LITERAL) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    if (!reserve_data_items(context, 1UL)) {
        return 0;
    }
    item = &context->owner->bytecode.data_items[
        context->owner->bytecode.data_count];
    memset(item, 0, sizeof(*item));
    item->line = node->line;
    if (node->type == AST_INTEGER_LITERAL) {
        magnitude = node->number;
        if ((node->flags & AST_FLAG_NEGATIVE) != 0) {
            if (magnitude > B32_I32_MIN_MAGNITUDE) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            item->integer = (magnitude == B32_I32_MIN_MAGNITUDE) ?
                (-2147483647L - 1L) : -(long)magnitude;
        } else {
            if (magnitude > B32_I32_MAX_VALUE) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            item->integer = (long)magnitude;
        }
        item->type = B32_TYPE_INTEGER;
    } else if (node->type == AST_FLOAT_LITERAL) {
        item->type = B32_TYPE_DOUBLE;
        if ((node->flags & AST_FLAG_NEGATIVE) != 0) {
            item->text = (char *)b32_memory_alloc(node->text_length + 2UL);
            if (item->text == (char *)0) {
                codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
                return 0;
            }
            item->text[0] = '-';
            memcpy(item->text + 1, node->text, (size_t)node->text_length);
            item->text[node->text_length + 1UL] = '\0';
            item->text_length = node->text_length + 1UL;
        } else {
            item->text = copy_text(node->text, node->text_length);
            item->text_length = node->text_length;
            if (item->text == (char *)0) {
                codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
                return 0;
            }
        }
    } else {
        item->type = B32_TYPE_STRING;
        if (!decode_data_string(node, &item->text, &item->text_length)) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
    }
    context->owner->bytecode.data_count++;
    return 1;
}

static int add_data_label(CODEGEN_CONTEXT *context,
                          const AST_NODE *node,
                          unsigned long procedure_index)
{
    B32_DATA_LABEL_ENTRY *entry;

    entry = (B32_DATA_LABEL_ENTRY *)b32_memory_alloc(
        (unsigned long)sizeof(B32_DATA_LABEL_ENTRY));
    if (entry == (B32_DATA_LABEL_ENTRY *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
        return 0;
    }
    memset(entry, 0, sizeof(*entry));
    entry->procedure_index = procedure_index;
    entry->numeric = (node->operation != TOK_IDENTIFIER);
    entry->number = node->number;
    entry->name = node->text;
    entry->name_length = node->text_length;
    entry->data_index = context->owner->bytecode.data_count;
    entry->next = context->data_labels;
    context->data_labels = entry;
    return 1;
}

static int collect_data_tree(CODEGEN_CONTEXT *context,
                             const AST_NODE *node,
                             unsigned long procedure_index)
{
    const AST_NODE *child;
    unsigned long nested_procedure;

    if (node == (const AST_NODE *)0 ||
        context->owner->error != CODEGEN_ERROR_NONE) {
        return context->owner->error == CODEGEN_ERROR_NONE;
    }
    if (node->type == AST_SUB_DECLARATION ||
        node->type == AST_FUNCTION_DECLARATION) {
        if (!procedure_find(&context->owner->bytecode, node->text,
                            node->text_length, &nested_procedure)) {
            codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
            return 0;
        }
        procedure_index = nested_procedure;
    }
    if (node->type == AST_LABEL &&
        !add_data_label(context, node, procedure_index)) {
        return 0;
    }
    if (node->type == AST_DATA) {
        child = node->first_child;
        while (child != (const AST_NODE *)0) {
            if (!append_data_item(context, child)) {
                return 0;
            }
            child = child->next;
        }
    }
    child = node->first_child;
    while (child != (const AST_NODE *)0) {
        if (!collect_data_tree(context, child, procedure_index)) {
            return 0;
        }
        child = child->next;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int find_data_label(const CODEGEN_CONTEXT *context,
                           unsigned long procedure_index,
                           const AST_NODE *target,
                           unsigned long *data_index)
{
    B32_DATA_LABEL_ENTRY *entry;
    int numeric;

    numeric = (target->operation != TOK_IDENTIFIER);
    entry = context->data_labels;
    while (entry != (B32_DATA_LABEL_ENTRY *)0) {
        if (entry->procedure_index == procedure_index &&
            entry->numeric == numeric) {
            if ((numeric && entry->number == target->number) ||
                (!numeric && ascii_equal(entry->name, entry->name_length,
                                         target->text,
                                         target->text_length))) {
                *data_index = entry->data_index;
                return 1;
            }
        }
        entry = entry->next;
    }
    return 0;
}

static void free_data_labels(CODEGEN_CONTEXT *context)
{
    B32_DATA_LABEL_ENTRY *entry;
    B32_DATA_LABEL_ENTRY *next;

    entry = context->data_labels;
    while (entry != (B32_DATA_LABEL_ENTRY *)0) {
        next = entry->next;
        b32_memory_free(entry);
        entry = next;
    }
    context->data_labels = (B32_DATA_LABEL_ENTRY *)0;
}

static unsigned long emit_simple(CODEGEN_CONTEXT *context, B32_OPCODE opcode,
                                 const AST_NODE *node)
{
    return emit(context, opcode, node, 0L, 0UL, 0UL,
                (const char *)0, 0UL);
}

static int add_patch(CODEGEN_CONTEXT *context, unsigned long instruction,
                     const AST_NODE *node)
{
    B32_PATCH_ENTRY *patch;
    B32_PATCH_ENTRY **tail;

    patch = (B32_PATCH_ENTRY *)b32_memory_alloc(
        (unsigned long)sizeof(B32_PATCH_ENTRY));
    if (patch == (B32_PATCH_ENTRY *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
        return 0;
    }
    memset(patch, 0, sizeof(B32_PATCH_ENTRY));
    patch->procedure_index = context->current_procedure;
    patch->instruction_index = instruction;
    patch->numeric = (node->operation != TOK_IDENTIFIER);
    patch->number = node->number;
    patch->name = node->text;
    patch->name_length = node->text_length;
    patch->line = node->line;
    patch->column = node->column;
    tail = &context->patches;
    while (*tail != (B32_PATCH_ENTRY *)0) {
        tail = &(*tail)->next;
    }
    *tail = patch;
    return 1;
}

static unsigned long emit_target_jump(CODEGEN_CONTEXT *context,
                                      B32_OPCODE opcode,
                                      const AST_NODE *node)
{
    unsigned long index;

    index = emit(context, opcode, node, 0L, 0UL, 0UL,
                 (const char *)0, 0UL);
    if (context->owner->error == CODEGEN_ERROR_NONE) {
        (void)add_patch(context, index, node);
    }
    return index;
}

static unsigned long emit_jump_placeholder(CODEGEN_CONTEXT *context,
                                           B32_OPCODE opcode,
                                           const AST_NODE *node)
{
    return emit(context, opcode, node, 0L, 0UL, 0UL,
                (const char *)0, 0UL);
}

static void patch_jump(CODEGEN_CONTEXT *context, unsigned long index,
                       unsigned long target)
{
    if (index < context->owner->bytecode.instruction_count) {
        context->owner->bytecode.instructions[index].operand = target;
    }
}

static int add_label(CODEGEN_CONTEXT *context, const AST_NODE *node,
                     unsigned long address)
{
    B32_LABEL_ENTRY *label;
    B32_LABEL_ENTRY *existing;

    existing = context->labels;
    while (existing != (B32_LABEL_ENTRY *)0) {
        if (existing->procedure_index == context->current_procedure) {
            if (node->operation == TOK_IDENTIFIER && !existing->numeric &&
                ascii_equal(existing->name, existing->name_length,
                            node->text, node->text_length)) {
                codegen_fail(context, CODEGEN_ERROR_DUPLICATE_LABEL, node);
                return 0;
            }
            if (node->operation != TOK_IDENTIFIER && existing->numeric &&
                existing->number == node->number) {
                codegen_fail(context, CODEGEN_ERROR_DUPLICATE_LABEL, node);
                return 0;
            }
        }
        existing = existing->next;
    }
    label = (B32_LABEL_ENTRY *)b32_memory_alloc(
        (unsigned long)sizeof(B32_LABEL_ENTRY));
    if (label == (B32_LABEL_ENTRY *)0) {
        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
        return 0;
    }
    memset(label, 0, sizeof(B32_LABEL_ENTRY));
    label->procedure_index = context->current_procedure;
    label->numeric = (node->operation != TOK_IDENTIFIER);
    label->number = node->number;
    label->name = node->text;
    label->name_length = node->text_length;
    label->address = address;
    label->next = context->labels;
    context->labels = label;
    return 1;
}

static void resolve_patches(CODEGEN_CONTEXT *context)
{
    B32_PATCH_ENTRY *patch;
    B32_LABEL_ENTRY *label;
    int found;

    patch = context->patches;
    while (patch != (B32_PATCH_ENTRY *)0 &&
           context->owner->error == CODEGEN_ERROR_NONE) {
        found = 0;
        label = context->labels;
        while (label != (B32_LABEL_ENTRY *)0) {
            if (label->procedure_index == patch->procedure_index &&
                label->numeric == patch->numeric) {
                if (patch->numeric && label->number == patch->number) {
                    found = 1;
                } else if (!patch->numeric &&
                           ascii_equal(label->name, label->name_length,
                                       patch->name, patch->name_length)) {
                    found = 1;
                }
                if (found) {
                    context->owner->bytecode.instructions[
                        patch->instruction_index].operand = label->address;
                    break;
                }
            }
            label = label->next;
        }
        if (!found) {
            codegen_fail(context, CODEGEN_ERROR_UNDEFINED_LABEL,
                         (const AST_NODE *)0);
            context->owner->error_line = patch->line;
            context->owner->error_column = patch->column;
        }
        patch = patch->next;
    }
}

static void free_internal_tables(CODEGEN_CONTEXT *context)
{
    B32_LABEL_ENTRY *label;
    B32_LABEL_ENTRY *next_label;
    B32_PATCH_ENTRY *patch;
    B32_PATCH_ENTRY *next_patch;

    label = context->labels;
    while (label != (B32_LABEL_ENTRY *)0) {
        next_label = label->next;
        b32_memory_free(label);
        label = next_label;
    }
    patch = context->patches;
    while (patch != (B32_PATCH_ENTRY *)0) {
        next_patch = patch->next;
        b32_memory_free(patch);
        patch = next_patch;
    }
    context->labels = (B32_LABEL_ENTRY *)0;
    context->patches = (B32_PATCH_ENTRY *)0;
}

static B32_OPCODE opcode_for_binary(TOKEN_TYPE operation)
{
    switch (operation) {
        case TOK_PLUS: return BC_ADD;
        case TOK_MINUS: return BC_SUBTRACT;
        case TOK_MULTIPLY: return BC_MULTIPLY;
        case TOK_DIVIDE: return BC_DIVIDE;
        case TOK_MOD: return BC_MODULO;
        case TOK_POWER: return BC_POWER;
        case TOK_AND: return BC_LOGICAL_AND;
        case TOK_OR: return BC_LOGICAL_OR;
        case TOK_XOR: return BC_LOGICAL_XOR;
        case TOK_EQUAL: return BC_EQUAL;
        case TOK_NOT_EQUAL: return BC_NOT_EQUAL;
        case TOK_LESS: return BC_LESS;
        case TOK_GREATER: return BC_GREATER;
        case TOK_LESS_EQUAL: return BC_LESS_EQUAL;
        case TOK_GREATER_EQUAL: return BC_GREATER_EQUAL;
        default: return BC_NOP;
    }
}

static int compile_expression(CODEGEN_CONTEXT *context,
                              const AST_NODE *node);
static int compile_statement(CODEGEN_CONTEXT *context,
                             const AST_NODE *node);
static int compile_block(CODEGEN_CONTEXT *context, const AST_NODE *block);

static int compile_call_arguments(CODEGEN_CONTEXT *context,
                                  const B32_PROCEDURE_INFO *procedure,
                                  const AST_NODE *argument,
                                  const AST_NODE *call_node)
{
    unsigned long i;
    const B32_PARAMETER_INFO *parameter;
    B32_STORAGE_CLASS storage;

    i = 0UL;
    while (argument != (const AST_NODE *)0) {
        if (i >= procedure->parameter_count) {
            codegen_fail(context, CODEGEN_ERROR_INVALID_AST, call_node);
            return 0;
        }
        parameter = &procedure->parameters[i];
        if (parameter->is_array) {
            if (argument->type != AST_IDENTIFIER) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, argument);
                return 0;
            }
            storage = actual_storage_for_name(context, argument->text,
                                              argument->text_length);
            (void)emit(context, BC_PUSH_ARRAY_REFERENCE, argument, 0L,
                       (unsigned long)storage, 0UL,
                       argument->text, argument->text_length);
        } else if (!compile_expression(context, argument)) {
            return 0;
        }
        argument = argument->next;
        i++;
    }
    if (i != procedure->parameter_count) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, call_node);
        return 0;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_expression(CODEGEN_CONTEXT *context,
                              const AST_NODE *node)
{
    const AST_NODE *left;
    const AST_NODE *right;
    unsigned long procedure_index;
    B32_STORAGE_CLASS storage;
    B32_OPCODE opcode;
    B32_INTRINSIC intrinsic;
    unsigned long argument_count;
    long value;

    if (node == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    switch (node->type) {
        case AST_INTEGER_LITERAL:
            value = (long)node->number;
            if ((node->flags & AST_FLAG_NEGATIVE) != 0) {
                value = -value;
            }
            (void)emit(context, BC_PUSH_I32, node, value, 0UL, 0UL,
                       (const char *)0, 0UL);
            break;

        case AST_FLOAT_LITERAL:
            (void)emit(context, BC_PUSH_F64, node, 0L, 0UL, 0UL,
                       node->text, node->text_length);
            break;

        case AST_BOOLEAN_LITERAL:
            value = (node->operation == TOK_TRUE) ? -1L : 0L;
            (void)emit(context, BC_PUSH_I32, node, value, 0UL, 0UL,
                       (const char *)0, 0UL);
            break;

        case AST_STRING_LITERAL:
            (void)emit(context, BC_PUSH_STRING, node, 0L, 0UL, 0UL,
                       node->text, node->text_length);
            break;

        case AST_IDENTIFIER:
            if (ascii_equal(node->text, node->text_length, "ERR", 3UL)) {
                (void)emit_simple(context, BC_LOAD_ERR, node);
            } else if (ascii_equal(node->text, node->text_length,
                                   "ERR$", 4UL)) {
                (void)emit_simple(context, BC_LOAD_ERR_STRING, node);
            } else if (ascii_equal(node->text, node->text_length,
                                   "DATE$", 5UL) ||
                       ascii_equal(node->text, node->text_length,
                                   "TIME$", 5UL) ||
                       ascii_equal(node->text, node->text_length,
                                   "TIMER", 5UL) ||
                       ascii_equal(node->text, node->text_length,
                                   "INKEY$", 6UL)) {
                intrinsic = intrinsic_from_name(node->text, node->text_length);
                (void)emit(context, BC_CALL_INTRINSIC, node, 0L,
                           (unsigned long)intrinsic, 0UL,
                           node->text, node->text_length);
            } else {
                storage = actual_storage_for_name(context, node->text,
                                                  node->text_length);
                (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
                           (unsigned long)storage, 0UL,
                           node->text, node->text_length);
            }
            break;

        case AST_APPLY:
            if (ascii_equal(node->text, node->text_length,
                            "SCREENWIDTH", 11UL)) {
                if (node->first_child != (const AST_NODE *)0) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                    return 0;
                }
                (void)emit_simple(context, BC_SCREEN_WIDTH, node);
                break;
            }
            if (ascii_equal(node->text, node->text_length,
                            "SCREENHEIGHT", 12UL)) {
                if (node->first_child != (const AST_NODE *)0) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                    return 0;
                }
                (void)emit_simple(context, BC_SCREEN_HEIGHT, node);
                break;
            }
            if (ascii_equal(node->text, node->text_length, "EOF", 3UL)) {
                if (node->first_child == (const AST_NODE *)0 ||
                    node->first_child->next != (const AST_NODE *)0 ||
                    !compile_expression(context, node->first_child)) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                    return 0;
                }
                (void)emit_simple(context, BC_EOF_FILE, node);
                break;
            }
            intrinsic = intrinsic_from_name(node->text, node->text_length);
            if (intrinsic != (B32_INTRINSIC)0) {
                argument_count = count_expression_arguments(node->first_child);
                left = node->first_child;
                while (left != (const AST_NODE *)0) {
                    if (!compile_expression(context, left)) {
                        return 0;
                    }
                    left = left->next;
                }
                (void)emit(context, BC_CALL_INTRINSIC, node, 0L,
                           (unsigned long)intrinsic, argument_count,
                           node->text, node->text_length);
                break;
            }
            if (procedure_find(&context->owner->bytecode, node->text,
                               node->text_length, &procedure_index)) {
                if (!context->owner->bytecode.procedures[
                    procedure_index].is_function) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                    return 0;
                }
                if (!compile_call_arguments(context,
                        &context->owner->bytecode.procedures[procedure_index],
                        node->first_child, node)) {
                    return 0;
                }
                (void)emit(context, BC_CALL_FUNCTION, node, 0L,
                           procedure_index,
                           context->owner->bytecode.procedures[
                               procedure_index].parameter_count,
                           node->text, node->text_length);
            } else {
                left = node->first_child;
                if (left == (const AST_NODE *)0 || left->next != (const AST_NODE *)0) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                    return 0;
                }
                if (!compile_expression(context, left)) {
                    return 0;
                }
                storage = actual_storage_for_name(context, node->text,
                                                  node->text_length);
                (void)emit(context, BC_LOAD_ARRAY, node, 0L,
                           (unsigned long)storage, 0UL,
                           node->text, node->text_length);
            }
            break;

        case AST_UNARY_EXPRESSION:
            left = node->first_child;
            if (left == (const AST_NODE *)0 || left->next != (const AST_NODE *)0) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            if (node->operation == TOK_MINUS &&
                left->type == AST_INTEGER_LITERAL &&
                left->number == 2147483648UL) {
                (void)emit(context, BC_PUSH_I32, node, -2147483647L - 1L,
                           0UL, 0UL, (const char *)0, 0UL);
                break;
            }
            if (!compile_expression(context, left)) {
                return 0;
            }
            if (node->operation == TOK_MINUS) {
                opcode = BC_NEGATE;
            } else if (node->operation == TOK_NOT) {
                opcode = BC_LOGICAL_NOT;
            } else {
                return context->owner->error == CODEGEN_ERROR_NONE;
            }
            (void)emit(context, opcode, node, 0L, 0UL, 0UL,
                       (const char *)0, 0UL);
            break;

        case AST_BINARY_EXPRESSION:
            left = node->first_child;
            right = (left != (const AST_NODE *)0) ? left->next :
                    (const AST_NODE *)0;
            if (left == (const AST_NODE *)0 || right == (const AST_NODE *)0 ||
                right->next != (const AST_NODE *)0) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            if (!compile_expression(context, left) ||
                !compile_expression(context, right)) {
                return 0;
            }
            opcode = opcode_for_binary(node->operation);
            if (opcode == BC_NOP) {
                codegen_fail(context, CODEGEN_ERROR_UNSUPPORTED_NODE, node);
                return 0;
            }
            (void)emit(context, opcode, node, 0L, 0UL, 0UL,
                       (const char *)0, 0UL);
            break;

        default:
            codegen_fail(context, CODEGEN_ERROR_UNSUPPORTED_NODE, node);
            return 0;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int push_loop(CODEGEN_CONTEXT *context, B32_LOOP_CONTEXT *loop,
                     AST_NODE_TYPE type)
{
    memset(loop, 0, sizeof(B32_LOOP_CONTEXT));
    loop->type = type;
    loop->previous = context->loops;
    context->loops = loop;
    return 1;
}

static void pop_loop(CODEGEN_CONTEXT *context, B32_LOOP_CONTEXT *loop,
                     unsigned long exit_address)
{
    unsigned long i;

    for (i = 0UL; i < loop->break_count; i++) {
        patch_jump(context, loop->breaks[i], exit_address);
    }
    context->loops = loop->previous;
    b32_memory_free(loop->breaks);
}

static int add_loop_break(CODEGEN_CONTEXT *context, AST_NODE_TYPE type,
                          const AST_NODE *node)
{
    B32_LOOP_CONTEXT *loop;
    unsigned long *items;
    unsigned long capacity;

    loop = context->loops;
    while (loop != (B32_LOOP_CONTEXT *)0 && loop->type != type) {
        loop = loop->previous;
    }
    if (loop == (B32_LOOP_CONTEXT *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_CONTROL_FLOW, node);
        return 0;
    }
    if (loop->break_count == loop->break_capacity) {
        capacity = (loop->break_capacity == 0UL) ? 4UL :
                   loop->break_capacity * 2UL;
        items = (unsigned long *)b32_memory_alloc(
            capacity * (unsigned long)sizeof(unsigned long));
        if (items == (unsigned long *)0) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
        if (loop->break_count > 0UL) {
            memcpy(items, loop->breaks,
                   (size_t)(loop->break_count * sizeof(unsigned long)));
        }
        b32_memory_free(loop->breaks);
        loop->breaks = items;
        loop->break_capacity = capacity;
    }
    loop->breaks[loop->break_count++] =
        emit_jump_placeholder(context, BC_JUMP, node);
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_assignment(CODEGEN_CONTEXT *context,
                              const AST_NODE *node)
{
    const AST_NODE *left;
    const AST_NODE *right;
    B32_STORAGE_CLASS storage;

    left = node->first_child;
    right = (left != (const AST_NODE *)0) ? left->next :
            (const AST_NODE *)0;
    if (left == (const AST_NODE *)0 || right == (const AST_NODE *)0 ||
        right->next != (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    if (left->type == AST_APPLY) {
        if (!compile_expression(context, left->first_child) ||
            !compile_expression(context, right)) {
            return 0;
        }
        storage = actual_storage_for_name(context, left->text,
                                          left->text_length);
        (void)emit(context, BC_STORE_ARRAY, node, 0L,
                   (unsigned long)storage, 0UL,
                   left->text, left->text_length);
    } else if (left->type == AST_IDENTIFIER) {
        if (!compile_expression(context, right)) {
            return 0;
        }
        storage = actual_storage_for_name(context, left->text,
                                          left->text_length);
        (void)emit(context, BC_STORE_VARIABLE, node, 0L,
                   (unsigned long)storage, 0UL,
                   left->text, left->text_length);
    } else {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, left);
        return 0;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_if(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    const AST_NODE *condition;
    const AST_NODE *then_block;
    const AST_NODE *else_block;
    unsigned long false_jump;
    unsigned long end_jump;

    condition = node->first_child;
    then_block = (condition != (const AST_NODE *)0) ? condition->next :
                 (const AST_NODE *)0;
    else_block = (then_block != (const AST_NODE *)0) ? then_block->next :
                 (const AST_NODE *)0;
    if (condition == (const AST_NODE *)0 || then_block == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    if (!compile_expression(context, condition)) {
        return 0;
    }
    false_jump = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);
    if (!compile_block(context, then_block)) {
        return 0;
    }
    if (else_block != (const AST_NODE *)0) {
        end_jump = emit_jump_placeholder(context, BC_JUMP, node);
        patch_jump(context, false_jump,
                   context->owner->bytecode.instruction_count);
        if (!compile_block(context, else_block)) {
            return 0;
        }
        patch_jump(context, end_jump,
                   context->owner->bytecode.instruction_count);
    } else {
        patch_jump(context, false_jump,
                   context->owner->bytecode.instruction_count);
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_for(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    const AST_NODE *start_expr;
    const AST_NODE *end_expr;
    const AST_NODE *step_expr;
    const AST_NODE *body;
    B32_STORAGE_CLASS storage;
    unsigned long end_temp;
    unsigned long step_temp;
    unsigned long loop_start;
    unsigned long negative_step;
    unsigned long after_condition;
    unsigned long exit_jump;
    unsigned long exit_address;
    unsigned long negative_limit;
    unsigned long after_limit;
    unsigned long limit_jump;
    B32_LOOP_CONTEXT loop;

    start_expr = node->first_child;
    end_expr = (start_expr != (const AST_NODE *)0) ? start_expr->next :
               (const AST_NODE *)0;
    step_expr = (end_expr != (const AST_NODE *)0) ? end_expr->next :
                (const AST_NODE *)0;
    if ((node->flags & AST_FLAG_HAS_STEP) != 0) {
        body = (step_expr != (const AST_NODE *)0) ? step_expr->next :
               (const AST_NODE *)0;
    } else {
        body = step_expr;
        step_expr = (const AST_NODE *)0;
    }
    if (start_expr == (const AST_NODE *)0 || end_expr == (const AST_NODE *)0 ||
        body == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    storage = actual_storage_for_name(context, node->text, node->text_length);
    if (!compile_expression(context, start_expr)) {
        return 0;
    }
    (void)emit(context, BC_STORE_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    if (!compile_expression(context, end_expr)) {
        return 0;
    }
    end_temp = current_temporary(context);
    (void)emit(context, BC_STORE_TEMPORARY, node, 0L, end_temp, 0UL,
               (const char *)0, 0UL);
    if (step_expr != (const AST_NODE *)0) {
        if (!compile_expression(context, step_expr)) {
            return 0;
        }
    } else {
        (void)emit(context, BC_PUSH_I32, node, 1L, 0UL, 0UL,
                   (const char *)0, 0UL);
    }
    step_temp = current_temporary(context);
    (void)emit(context, BC_STORE_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);

    push_loop(context, &loop, AST_FOR);
    loop_start = context->owner->bytecode.instruction_count;
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit(context, BC_PUSH_I32, node, 0L, 0UL, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_GREATER_EQUAL, node);
    negative_step = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);
    (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, end_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_LESS_EQUAL, node);
    after_condition = emit_jump_placeholder(context, BC_JUMP, node);
    patch_jump(context, negative_step,
               context->owner->bytecode.instruction_count);
    (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, end_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_GREATER_EQUAL, node);
    patch_jump(context, after_condition,
               context->owner->bytecode.instruction_count);
    exit_jump = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);
    if (!compile_block(context, body)) {
        b32_memory_free(loop.breaks);
        return 0;
    }
    /* antes de somar o STEP, sai do laco se a soma estouraria o INTEGER:
       STEP >= 0: segue so se var <=  2147483647 - step
       STEP <  0: segue so se var >= -2147483648 - step */
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit(context, BC_PUSH_I32, node, 0L, 0UL, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_GREATER_EQUAL, node);
    negative_limit = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);
    (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_PUSH_I32, node, 2147483647L, 0UL, 0UL,
               (const char *)0, 0UL);
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_SUBTRACT, node);
    (void)emit_simple(context, BC_LESS_EQUAL, node);
    after_limit = emit_jump_placeholder(context, BC_JUMP, node);
    patch_jump(context, negative_limit,
               context->owner->bytecode.instruction_count);
    (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_PUSH_I32, node, -2147483647L - 1L, 0UL, 0UL,
               (const char *)0, 0UL);
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_SUBTRACT, node);
    (void)emit_simple(context, BC_GREATER_EQUAL, node);
    patch_jump(context, after_limit,
               context->owner->bytecode.instruction_count);
    limit_jump = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);

    (void)emit(context, BC_LOAD_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_LOAD_TEMPORARY, node, 0L, step_temp, 0UL,
               (const char *)0, 0UL);
    (void)emit_simple(context, BC_ADD, node);
    (void)emit(context, BC_STORE_VARIABLE, node, 0L,
               (unsigned long)storage, 0UL, node->text, node->text_length);
    (void)emit(context, BC_JUMP, node, 0L, loop_start, 0UL,
               (const char *)0, 0UL);
    exit_address = context->owner->bytecode.instruction_count;
    patch_jump(context, exit_jump, exit_address);
    patch_jump(context, limit_jump, exit_address);
    pop_loop(context, &loop, exit_address);
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_while(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    const AST_NODE *condition;
    const AST_NODE *body;
    unsigned long start;
    unsigned long exit_jump;
    unsigned long exit_address;
    B32_LOOP_CONTEXT loop;

    condition = node->first_child;
    body = (condition != (const AST_NODE *)0) ? condition->next :
           (const AST_NODE *)0;
    if (condition == (const AST_NODE *)0 || body == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    push_loop(context, &loop, AST_WHILE);
    start = context->owner->bytecode.instruction_count;
    if (!compile_expression(context, condition)) {
        b32_memory_free(loop.breaks);
        context->loops = loop.previous;
        return 0;
    }
    exit_jump = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, node);
    if (!compile_block(context, body)) {
        b32_memory_free(loop.breaks);
        context->loops = loop.previous;
        return 0;
    }
    (void)emit(context, BC_JUMP, node, 0L, start, 0UL,
               (const char *)0, 0UL);
    exit_address = context->owner->bytecode.instruction_count;
    patch_jump(context, exit_jump, exit_address);
    pop_loop(context, &loop, exit_address);
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_do(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    const AST_NODE *body;
    const AST_NODE *condition;
    unsigned long start;
    unsigned long exit_address;
    unsigned long conditional_jump;
    const AST_NODE *pre_condition;
    unsigned long pre_exit;
    B32_LOOP_CONTEXT loop;

    pre_condition = (const AST_NODE *)0;
    pre_exit = 0UL;
    body = node->first_child;
    if (node->number != 0UL && body != (const AST_NODE *)0) {
        pre_condition = body;
        body = body->next;
    }
    condition = (body != (const AST_NODE *)0) ? body->next :
                (const AST_NODE *)0;
    if (body == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    push_loop(context, &loop, AST_DO);
    start = context->owner->bytecode.instruction_count;
    if (pre_condition != (const AST_NODE *)0) {
        if (!compile_expression(context, pre_condition)) {
            b32_memory_free(loop.breaks);
            context->loops = loop.previous;
            return 0;
        }
        pre_exit = emit_jump_placeholder(context,
            (node->number == (unsigned long)TOK_UNTIL) ?
                BC_JUMP_IF_TRUE : BC_JUMP_IF_FALSE, node);
    }
    if (!compile_block(context, body)) {
        b32_memory_free(loop.breaks);
        context->loops = loop.previous;
        return 0;
    }
    if (condition != (const AST_NODE *)0) {
        if (!compile_expression(context, condition)) {
            b32_memory_free(loop.breaks);
            context->loops = loop.previous;
            return 0;
        }
        if (node->operation == TOK_UNTIL) {
            conditional_jump = emit_jump_placeholder(context,
                                                       BC_JUMP_IF_TRUE, node);
            (void)emit(context, BC_JUMP, node, 0L, start, 0UL,
                       (const char *)0, 0UL);
            patch_jump(context, conditional_jump,
                       context->owner->bytecode.instruction_count);
        } else if (node->operation == TOK_WHILE) {
            (void)emit(context, BC_JUMP_IF_TRUE, node, 0L, start, 0UL,
                       (const char *)0, 0UL);
        } else {
            codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
            b32_memory_free(loop.breaks);
            context->loops = loop.previous;
            return 0;
        }
    } else {
        (void)emit(context, BC_JUMP, node, 0L, start, 0UL,
                   (const char *)0, 0UL);
    }
    exit_address = context->owner->bytecode.instruction_count;
    if (pre_condition != (const AST_NODE *)0) {
        patch_jump(context, pre_exit, exit_address);
    }
    pop_loop(context, &loop, exit_address);
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static B32_OPCODE opcode_for_case_relation(TOKEN_TYPE operation)
{
    switch (operation) {
        case TOK_EQUAL: return BC_EQUAL;
        case TOK_NOT_EQUAL: return BC_NOT_EQUAL;
        case TOK_LESS: return BC_LESS;
        case TOK_GREATER: return BC_GREATER;
        case TOK_LESS_EQUAL: return BC_LESS_EQUAL;
        case TOK_GREATER_EQUAL: return BC_GREATER_EQUAL;
        default: return BC_NOP;
    }
}

static int compile_select(CODEGEN_CONTEXT *context, const AST_NODE *node)
{
    const AST_NODE *selector;
    const AST_NODE *case_node;
    const AST_NODE *case_item;
    const AST_NODE *case_body;
    const AST_NODE *first;
    const AST_NODE *second;
    unsigned long *case_jumps;
    unsigned long case_jump_count;
    unsigned long case_jump_capacity;
    unsigned long *end_jumps;
    unsigned long end_jump_count;
    unsigned long end_jump_capacity;
    unsigned long i;
    unsigned long body_address;
    unsigned long skip_case_jump;
    unsigned long selector_temp;
    B32_OPCODE relation_opcode;
    int has_default;

    selector = node->first_child;
    if (selector == (const AST_NODE *)0 ||
        !compile_expression(context, selector)) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    selector_temp = current_temporary(context);
    (void)emit(context, BC_STORE_TEMPORARY, node, 0L, selector_temp, 0UL,
               (const char *)0, 0UL);
    end_jumps = (unsigned long *)0;
    end_jump_count = 0UL;
    end_jump_capacity = 0UL;
    case_node = selector->next;
    has_default = 0;
    while (case_node != (const AST_NODE *)0 &&
           context->owner->error == CODEGEN_ERROR_NONE) {
        case_jumps = (unsigned long *)0;
        case_jump_count = 0UL;
        case_jump_capacity = 0UL;
        case_body = (const AST_NODE *)0;
        case_item = case_node->first_child;
        if ((case_node->flags & AST_FLAG_CASE_ELSE) != 0) {
            has_default = 1;
            case_body = case_item;
        } else {
            while (case_item != (const AST_NODE *)0 &&
                   case_item->type != AST_BLOCK) {
                if (case_item->type == AST_CASE_RANGE) {
                    first = case_item->first_child;
                    second = (first != (const AST_NODE *)0) ? first->next :
                             (const AST_NODE *)0;
                    if (first == (const AST_NODE *)0 ||
                        second == (const AST_NODE *)0 ||
                        second->next != (const AST_NODE *)0) {
                        codegen_fail(context, CODEGEN_ERROR_INVALID_AST,
                                     case_item);
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    /* selector >= lower AND selector <= upper */
                    (void)emit(context, BC_LOAD_TEMPORARY, case_item, 0L,
                               selector_temp, 0UL, (const char *)0, 0UL);
                    if (!compile_expression(context, first)) {
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    (void)emit_simple(context, BC_GREATER_EQUAL, case_item);
                    (void)emit(context, BC_LOAD_TEMPORARY, case_item, 0L,
                               selector_temp, 0UL, (const char *)0, 0UL);
                    if (!compile_expression(context, second)) {
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    (void)emit_simple(context, BC_LESS_EQUAL, case_item);
                    (void)emit_simple(context, BC_LOGICAL_AND, case_item);
                } else if (case_item->type == AST_CASE_IS) {
                    first = case_item->first_child;
                    relation_opcode = opcode_for_case_relation(
                        case_item->operation);
                    if (first == (const AST_NODE *)0 ||
                        first->next != (const AST_NODE *)0 ||
                        relation_opcode == BC_NOP) {
                        codegen_fail(context, CODEGEN_ERROR_INVALID_AST,
                                     case_item);
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    (void)emit(context, BC_LOAD_TEMPORARY, case_item, 0L,
                               selector_temp, 0UL, (const char *)0, 0UL);
                    if (!compile_expression(context, first)) {
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    (void)emit_simple(context, relation_opcode, case_item);
                } else {
                    (void)emit(context, BC_LOAD_TEMPORARY, case_item, 0L,
                               selector_temp, 0UL, (const char *)0, 0UL);
                    if (!compile_expression(context, case_item)) {
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    (void)emit_simple(context, BC_EQUAL, case_item);
                }
                if (case_jump_count == case_jump_capacity) {
                    unsigned long capacity;
                    unsigned long *items;
                    capacity = (case_jump_capacity == 0UL) ? 4UL :
                               case_jump_capacity * 2UL;
                    items = (unsigned long *)b32_memory_alloc(
                        capacity * (unsigned long)sizeof(unsigned long));
                    if (items == (unsigned long *)0) {
                        codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY,
                                     case_item);
                        b32_memory_free(case_jumps);
                        b32_memory_free(end_jumps);
                        return 0;
                    }
                    if (case_jump_count > 0UL) {
                        memcpy(items, case_jumps,
                               (size_t)(case_jump_count * sizeof(unsigned long)));
                    }
                    b32_memory_free(case_jumps);
                    case_jumps = items;
                    case_jump_capacity = capacity;
                }
                case_jumps[case_jump_count++] = emit_jump_placeholder(
                    context, BC_JUMP_IF_TRUE, case_item);
                case_item = case_item->next;
            }
            case_body = case_item;
        }
        if (case_body == (const AST_NODE *)0 ||
            case_body->type != AST_BLOCK) {
            codegen_fail(context, CODEGEN_ERROR_INVALID_AST, case_node);
            b32_memory_free(case_jumps);
            b32_memory_free(end_jumps);
            return 0;
        }
        skip_case_jump = 0UL;
        if ((case_node->flags & AST_FLAG_CASE_ELSE) == 0) {
            skip_case_jump = emit_jump_placeholder(context, BC_JUMP,
                                                   case_node);
        }
        body_address = context->owner->bytecode.instruction_count;
        for (i = 0UL; i < case_jump_count; i++) {
            patch_jump(context, case_jumps[i], body_address);
        }
        b32_memory_free(case_jumps);
        if (!compile_block(context, case_body)) {
            b32_memory_free(end_jumps);
            return 0;
        }
        if (end_jump_count == end_jump_capacity) {
            unsigned long capacity;
            unsigned long *items;
            capacity = (end_jump_capacity == 0UL) ? 4UL :
                       end_jump_capacity * 2UL;
            items = (unsigned long *)b32_memory_alloc(
                capacity * (unsigned long)sizeof(unsigned long));
            if (items == (unsigned long *)0) {
                codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, case_node);
                b32_memory_free(end_jumps);
                return 0;
            }
            if (end_jump_count > 0UL) {
                memcpy(items, end_jumps,
                       (size_t)(end_jump_count * sizeof(unsigned long)));
            }
            b32_memory_free(end_jumps);
            end_jumps = items;
            end_jump_capacity = capacity;
        }
        end_jumps[end_jump_count++] = emit_jump_placeholder(context,
                                                            BC_JUMP, case_node);
        if ((case_node->flags & AST_FLAG_CASE_ELSE) == 0) {
            patch_jump(context, skip_case_jump,
                       context->owner->bytecode.instruction_count);
        }
        case_node = case_node->next;
        if (has_default) {
            break;
        }
    }
    body_address = context->owner->bytecode.instruction_count;
    for (i = 0UL; i < end_jump_count; i++) {
        patch_jump(context, end_jumps[i], body_address);
    }
    b32_memory_free(end_jumps);
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_store_input_target(CODEGEN_CONTEXT *context,
                                      const AST_NODE *target,
                                      const AST_NODE *input_node,
                                      int first_target,
                                      int last_target)
{
    B32_STORAGE_CLASS storage;
    unsigned long auxiliary;

    if (target->type == AST_APPLY) {
        if (!compile_expression(context, target->first_child)) {
            return 0;
        }
    }
    if (input_node->type == AST_LINE_INPUT ||
        (target->flags & AST_FLAG_TYPE_STRING) != 0) {
        auxiliary = B32_TYPE_STRING;
    } else if ((target->flags & AST_FLAG_TYPE_DOUBLE) != 0) {
        auxiliary = B32_TYPE_DOUBLE;
    } else {
        auxiliary = B32_TYPE_INTEGER;
    }
    if (first_target) {
        auxiliary |= B32_INPUT_BEGIN;
    }
    if (last_target) {
        auxiliary |= B32_INPUT_END;
    }
    if (first_target && (input_node->flags & AST_FLAG_PROMPT) != 0) {
        auxiliary |= B32_INPUT_HAS_PROMPT;
        (void)emit(context, BC_INPUT_VALUE, input_node, 0L,
                   input_node->number, auxiliary,
                   input_node->text, input_node->text_length);
    } else {
        (void)emit(context, BC_INPUT_VALUE, input_node, 0L,
                   input_node->number, auxiliary,
                   (const char *)0, 0UL);
    }
    if ((input_node->flags & AST_FLAG_FILE) != 0) {
        context->owner->bytecode.instructions[
            context->owner->bytecode.instruction_count - 1UL].auxiliary |= B32_INPUT_FROM_FILE;
    }
    if (input_node->type == AST_LINE_INPUT) {
        context->owner->bytecode.instructions[
            context->owner->bytecode.instruction_count - 1UL].auxiliary |= B32_INPUT_LINE_MODE;
    }
    storage = actual_storage_for_name(context, target->text,
                                      target->text_length);
    if (target->type == AST_APPLY) {
        (void)emit(context, BC_STORE_ARRAY, target, 0L,
                   (unsigned long)storage, 0UL,
                   target->text, target->text_length);
    } else {
        (void)emit(context, BC_STORE_VARIABLE, target, 0L,
                   (unsigned long)storage, 0UL,
                   target->text, target->text_length);
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_on_branch(CODEGEN_CONTEXT *context,
                             const AST_NODE *node)
{
    const AST_NODE *selector;
    const AST_NODE *target;
    unsigned long target_count;
    unsigned long index;
    unsigned long false_jump;
    unsigned long end_address;
    unsigned long *end_jumps;
    unsigned long end_jump_count;
    unsigned long i;
    B32_OPCODE branch_opcode;

    selector = node->first_child;
    if (selector == (const AST_NODE *)0) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    target = selector->next;
    target_count = 0UL;
    while (target != (const AST_NODE *)0) {
        target_count++;
        target = target->next;
    }
    if (target_count == 0UL) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
        return 0;
    }
    end_jumps = (unsigned long *)0;
    end_jump_count = 0UL;
    if (node->operation == TOK_GOSUB) {
        if (target_count > (unsigned long)(~0UL) /
                           (unsigned long)sizeof(unsigned long)) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
        end_jumps = (unsigned long *)b32_memory_alloc(
            target_count * (unsigned long)sizeof(unsigned long));
        if (end_jumps == (unsigned long *)0) {
            codegen_fail(context, CODEGEN_ERROR_OUT_OF_MEMORY, node);
            return 0;
        }
    }
    if (!compile_expression(context, selector)) {
        b32_memory_free(end_jumps);
        return 0;
    }
    branch_opcode = (node->operation == TOK_GOSUB) ? BC_GOSUB : BC_JUMP;
    target = selector->next;
    index = 1UL;
    while (target != (const AST_NODE *)0 &&
           context->owner->error == CODEGEN_ERROR_NONE) {
        (void)emit_simple(context, BC_DUPLICATE, target);
        (void)emit(context, BC_PUSH_I32, target, (long)index,
                   0UL, 0UL, (const char *)0, 0UL);
        (void)emit_simple(context, BC_EQUAL, target);
        false_jump = emit_jump_placeholder(context, BC_JUMP_IF_FALSE, target);
        (void)emit_simple(context, BC_POP, target);
        (void)emit_target_jump(context, branch_opcode, target);
        if (node->operation == TOK_GOSUB) {
            end_jumps[end_jump_count++] = emit_jump_placeholder(
                context, BC_JUMP, target);
        }
        patch_jump(context, false_jump,
                   context->owner->bytecode.instruction_count);
        target = target->next;
        index++;
    }
    (void)emit_simple(context, BC_POP, node);
    end_address = context->owner->bytecode.instruction_count;
    for (i = 0UL; i < end_jump_count; i++) {
        patch_jump(context, end_jumps[i], end_address);
    }
    b32_memory_free(end_jumps);
    return context->owner->error == CODEGEN_ERROR_NONE;
}


static int compile_statement(CODEGEN_CONTEXT *context,
                             const AST_NODE *node)
{
    const AST_NODE *child;
    const AST_NODE *left;
    const AST_NODE *right;
    const B32_PROCEDURE_INFO *procedure;
    unsigned long procedure_index;
    unsigned long jump_index;
    unsigned long i;
    B32_STORAGE_CLASS storage;

    if (node == (const AST_NODE *)0) {
        return 1;
    }
    switch (node->type) {
        case AST_BLOCK:
            return compile_block(context, node);

        case AST_LABEL:
            if (!add_label(context, node,
                           context->owner->bytecode.instruction_count)) {
                return 0;
            }
            (void)emit_simple(context, BC_NOP, node);
            break;

        case AST_REM:
        case AST_GLOBAL:
        case AST_DATA:
        case AST_OPTION_BASE:
            break;

        case AST_READ:
            child = node->first_child;
            while (child != (const AST_NODE *)0) {
                storage = actual_storage_for_name(context, child->text,
                                                  child->text_length);
                if (child->type == AST_APPLY &&
                    !compile_expression(context, child->first_child)) {
                    return 0;
                }
                (void)emit(context, BC_READ_DATA, child, 0L,
                           (unsigned long)(((child->flags &
                           AST_FLAG_TYPE_STRING) != 0) ? B32_TYPE_STRING :
                           (((child->flags & AST_FLAG_TYPE_DOUBLE) != 0) ?
                           B32_TYPE_DOUBLE : B32_TYPE_INTEGER)), 0UL,
                           (const char *)0, 0UL);
                if (child->type == AST_APPLY) {
                    (void)emit(context, BC_STORE_ARRAY, child, 0L,
                               (unsigned long)storage, 0UL,
                               child->text, child->text_length);
                } else {
                    (void)emit(context, BC_STORE_VARIABLE, child, 0L,
                               (unsigned long)storage, 0UL,
                               child->text, child->text_length);
                }
                child = child->next;
            }
            break;

        case AST_RESTORE:
            if (node->text == (const char *)0) {
                (void)emit(context, BC_RESTORE_DATA, node, 0L, 0UL,
                           0UL, (const char *)0, 0UL);
            } else {
                unsigned long restore_index;
                if (!find_data_label(context, context->current_procedure,
                                     node, &restore_index)) {
                    codegen_fail(context, CODEGEN_ERROR_UNDEFINED_LABEL,
                                 node);
                    return 0;
                }
                (void)emit(context, BC_RESTORE_DATA, node, 0L,
                           restore_index, 0UL, (const char *)0, 0UL);
            }
            break;

        case AST_ASSIGN:
            return compile_assignment(context, node);

        case AST_PRINT:
            child = node->first_child;
            if (child == (const AST_NODE *)0) {
                (void)emit(context, BC_PRINT_NEWLINE, node, 0L,
                    ((node->flags & AST_FLAG_FILE) != 0) ? node->number : 0UL,
                    ((node->flags & AST_FLAG_FILE) != 0) ?
                        B32_PRINT_TO_FILE : 0UL,
                    (const char *)0, 0UL);
                break;
            }
            while (child != (const AST_NODE *)0) {
                left = child->first_child;
                if (left == (const AST_NODE *)0 ||
                    !compile_expression(context, left)) {
                    codegen_fail(context, CODEGEN_ERROR_INVALID_AST, child);
                    return 0;
                }
                (void)emit(context, BC_PRINT_VALUE, child, 0L,
                    ((node->flags & AST_FLAG_FILE) != 0) ? node->number : 0UL,
                    (unsigned long)child->flags |
                    (((node->flags & AST_FLAG_FILE) != 0) ? B32_PRINT_TO_FILE : 0UL),
                    (const char *)0, 0UL);
                child = child->next;
            }
            break;

        case AST_INPUT:
        case AST_LINE_INPUT:
            child = node->first_child;
            i = 0UL;
            while (child != (const AST_NODE *)0) {
                if (!compile_store_input_target(context, child, node,
                                                i == 0UL,
                                                child->next ==
                                                    (const AST_NODE *)0)) {
                    return 0;
                }
                child = child->next;
                i++;
            }
            break;

        case AST_DIM:
            child = node->first_child;
            while (child != (const AST_NODE *)0) {
                storage = actual_storage_for_name(context, child->text,
                                                  child->text_length);
                if ((child->flags & AST_FLAG_ARRAY) != 0) {
                    if (!compile_expression(context, child->first_child)) {
                        return 0;
                    }
                    (void)emit(context, BC_DECLARE_ARRAY, child,
                        (long)context->array_base,
                        (unsigned long)storage,
                type_from_token(child->operation, child->text,
                                child->text_length),
                        child->text, child->text_length);
                } else {
                    (void)emit(context, BC_DECLARE_SCALAR, child, 0L,
                        (unsigned long)storage,
                        type_from_token(child->operation, child->text,
                                        child->text_length),
                        child->text, child->text_length);
                }
                child = child->next;
            }
            break;

        case AST_IF:
            return compile_if(context, node);

        case AST_FOR:
            return compile_for(context, node);

        case AST_WHILE:
            return compile_while(context, node);

        case AST_DO:
            return compile_do(context, node);

        case AST_EXIT:
            if (node->operation == TOK_FOR) {
                return add_loop_break(context, AST_FOR, node);
            }
            if (node->operation == TOK_WHILE) {
                return add_loop_break(context, AST_WHILE, node);
            }
            if (node->operation == TOK_DO) {
                return add_loop_break(context, AST_DO, node);
            }
            codegen_fail(context, CODEGEN_ERROR_INVALID_CONTROL_FLOW, node);
            return 0;

        case AST_CALL_STATEMENT:
            if (!procedure_find(&context->owner->bytecode, node->text,
                                node->text_length, &procedure_index)) {
                codegen_fail(context, CODEGEN_ERROR_UNDEFINED_PROCEDURE, node);
                return 0;
            }
            procedure = &context->owner->bytecode.procedures[procedure_index];
            if (procedure->is_function ||
                !compile_call_arguments(context, procedure,
                                        node->first_child, node)) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            (void)emit(context, BC_CALL_SUB, node, 0L, procedure_index,
                       procedure->parameter_count, node->text, node->text_length);
            break;

        case AST_GOTO:
            (void)emit_target_jump(context, BC_JUMP, node);
            break;

        case AST_GOSUB:
            (void)emit_target_jump(context, BC_GOSUB, node);
            break;

        case AST_RETURN:
            /* RETURN unwinds the most recent return context: a GOSUB frame,
               otherwise the active SUB/FUNCTION frame. */
            (void)emit_simple(context, BC_RETURN_CONTEXT, node);
            break;

        case AST_STOP:
            (void)emit_simple(context, BC_STOP, node);
            break;

        case AST_END:
            (void)emit_simple(context, BC_HALT, node);
            break;

        case AST_CLS:
            (void)emit_simple(context, BC_CLEAR_SCREEN, node);
            break;

        case AST_COLOR:
            left = node->first_child;
            right = (left != (const AST_NODE *)0) ? left->next :
                    (const AST_NODE *)0;
            if (left == (const AST_NODE *)0 || right == (const AST_NODE *)0 ||
                right->next != (const AST_NODE *)0 ||
                !compile_expression(context, left) ||
                !compile_expression(context, right)) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            (void)emit_simple(context, BC_SET_COLOR, node);
            break;

        case AST_LOCATE:
            left = node->first_child;
            right = (left != (const AST_NODE *)0) ? left->next :
                    (const AST_NODE *)0;
            if (left == (const AST_NODE *)0 || right == (const AST_NODE *)0 ||
                !compile_expression(context, left) ||
                !compile_expression(context, right)) {
                codegen_fail(context, CODEGEN_ERROR_INVALID_AST, node);
                return 0;
            }
            (void)emit_simple(context, BC_LOCATE, node);
            break;

        case AST_OPEN:
            child = node->first_child;
            if (child == (const AST_NODE *)0 ||
                !compile_expression(context, child)) {
                return 0;
            }
            (void)emit(context, BC_OPEN_FILE, node, 0L, node->number,
                       (unsigned long)node->operation,
                       (const char *)0, 0UL);
            break;

        case AST_CLOSE:
            child = node->first_child;
            if (child == (const AST_NODE *)0) {
                (void)emit(context, BC_CLOSE_FILE, node, 0L, 0UL, 0x1UL,
                           (const char *)0, 0UL);
            }
            while (child != (const AST_NODE *)0) {
                (void)emit(context, BC_CLOSE_FILE, child, 0L, child->number,
                           0UL, (const char *)0, 0UL);
                child = child->next;
            }
            break;

        case AST_GET:
        case AST_PUT:
            left = node->first_child;
            right = (left != (const AST_NODE *)0) ? left->next :
                    (const AST_NODE *)0;
            if (left == (const AST_NODE *)0 || right == (const AST_NODE *)0 ||
                !compile_expression(context, left)) {
                return 0;
            }
            if (node->type == AST_PUT) {
                if (!compile_expression(context, right)) {
                    return 0;
                }
                (void)emit(context, BC_PUT_VALUE, node, 0L, node->number,
                           0UL, (const char *)0, 0UL);
            } else {
                (void)emit(context, BC_GET_VALUE, node, 0L, node->number,
                           type_from_name(right->text, right->text_length),
                           (const char *)0, 0UL);
                storage = actual_storage_for_name(context, right->text,
                                                  right->text_length);
                if (right->type == AST_APPLY) {
                    if (!compile_expression(context, right->first_child)) {
                        return 0;
                    }
                    (void)emit_simple(context, BC_SWAP, right);
                    (void)emit(context, BC_STORE_ARRAY, right, 0L,
                               (unsigned long)storage, 0UL,
                               right->text, right->text_length);
                } else {
                    (void)emit(context, BC_STORE_VARIABLE, right, 0L,
                               (unsigned long)storage, 0UL,
                               right->text, right->text_length);
                }
            }
            break;

        case AST_ON_BRANCH:
            return compile_on_branch(context, node);

        case AST_RANDOMIZE:
            child = node->first_child;
            if (child != (const AST_NODE *)0 &&
                !compile_expression(context, child)) {
                return 0;
            }
            (void)emit(context, BC_RANDOMIZE, node, 0L,
                       child != (const AST_NODE *)0 ? 1UL : 0UL,
                       0UL, (const char *)0, 0UL);
            break;

        case AST_ON_ERROR_GOTO:
            if ((node->flags & AST_FLAG_DISABLE_ERROR_HANDLER) != 0) {
                (void)emit(context, BC_SET_ERROR_HANDLER, node, 0L, 0UL,
                           1UL, (const char *)0, 0UL);
            } else {
                (void)emit_target_jump(context, BC_SET_ERROR_HANDLER, node);
            }
            break;

        case AST_RESUME:
            if (node->operation == TOK_NEXT) {
                (void)emit_simple(context, BC_RESUME_NEXT, node);
            } else if (node->text != (const char *)0) {
                jump_index = emit_jump_placeholder(context, BC_RESUME_TO, node);
                (void)add_patch(context, jump_index, node);
            } else {
                (void)emit_simple(context, BC_RESUME, node);
            }
            break;

        case AST_SELECT:
            return compile_select(context, node);

        case AST_SUB_DECLARATION:
        case AST_FUNCTION_DECLARATION:
            /* Procedure bodies are emitted after the main program. */
            break;

        default:
            codegen_fail(context, CODEGEN_ERROR_UNSUPPORTED_NODE, node);
            return 0;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_statement_marked(CODEGEN_CONTEXT *context,
                                    const AST_NODE *statement)
{
    unsigned long previous_id;
    int ok;

    previous_id = context->current_statement_id;
    context->next_statement_id++;
    if (context->next_statement_id == 0UL) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_CONTROL_FLOW, statement);
        return 0;
    }
    context->current_statement_id = context->next_statement_id;
    (void)emit_simple(context, BC_STATEMENT_BEGIN, statement);
    ok = compile_statement(context, statement);
    if (ok) {
        (void)emit_simple(context, BC_STATEMENT_END, statement);
    }
    context->current_statement_id = previous_id;
    return ok && context->owner->error == CODEGEN_ERROR_NONE;
}

static int compile_block(CODEGEN_CONTEXT *context, const AST_NODE *block)
{
    const AST_NODE *statement;

    if (block == (const AST_NODE *)0 || block->type != AST_BLOCK) {
        codegen_fail(context, CODEGEN_ERROR_INVALID_AST, block);
        return 0;
    }
    statement = block->first_child;
    while (statement != (const AST_NODE *)0 &&
           context->owner->error == CODEGEN_ERROR_NONE) {
        if (!compile_statement_marked(context, statement)) {
            return 0;
        }
        statement = statement->next;
    }
    return context->owner->error == CODEGEN_ERROR_NONE;
}

void codegen_init(CODEGEN *codegen)
{
    if (codegen != (CODEGEN *)0) {
        memset(codegen, 0, sizeof(CODEGEN));
    }
}

int codegen_generate(CODEGEN *codegen, const AST_NODE *program)
{
    CODEGEN_CONTEXT context;
    const AST_NODE *root_block;
    const AST_NODE *statement;
    const AST_NODE *body;
    unsigned long i;

    if (codegen == (CODEGEN *)0 || program == (const AST_NODE *)0 ||
        program->type != AST_PROGRAM) {
        return 0;
    }
    if (codegen->error != CODEGEN_ERROR_NONE ||
        codegen->bytecode.instruction_count != 0UL ||
        codegen->bytecode.procedure_count != 0UL) {
        return 0;
    }
    memset(&context, 0, sizeof(context));
    context.owner = codegen;
    context.current_procedure = B32_NO_PROCEDURE;
    context.array_base = 0UL;
    root_block = program->first_child;
    if (root_block == (const AST_NODE *)0 || root_block->type != AST_BLOCK) {
        codegen_fail(&context, CODEGEN_ERROR_INVALID_AST, program);
        return 0;
    }

    statement = root_block->first_child;
    while (statement != (const AST_NODE *)0) {
        if (statement->type == AST_OPTION_BASE) {
            context.array_base = statement->number;
        }
        statement = statement->next;
    }
    statement = root_block->first_child;
    while (statement != (const AST_NODE *)0) {
        if (statement->type == AST_SUB_DECLARATION ||
            statement->type == AST_FUNCTION_DECLARATION) {
            if (!add_procedure(&context, statement)) {
                break;
            }
        }
        statement = statement->next;
    }
    if (codegen->error == CODEGEN_ERROR_NONE &&
        !collect_data_tree(&context, root_block, B32_NO_PROCEDURE)) {
        /* collect_data_tree records the diagnostic in CODEGEN. */
    }
    if (codegen->error != CODEGEN_ERROR_NONE) {
        free_internal_tables(&context);
        free_data_labels(&context);
        return 0;
    }

    statement = root_block->first_child;
    while (statement != (const AST_NODE *)0 &&
           codegen->error == CODEGEN_ERROR_NONE) {
        if (statement->type != AST_SUB_DECLARATION &&
            statement->type != AST_FUNCTION_DECLARATION) {
            if (!compile_statement_marked(&context, statement)) {
                break;
            }
        }
        statement = statement->next;
    }
    (void)emit_simple(&context, BC_HALT, program);

    for (i = 0UL; i < codegen->bytecode.procedure_count &&
                  codegen->error == CODEGEN_ERROR_NONE; i++) {
        statement = root_block->first_child;
        while (statement != (const AST_NODE *)0) {
            if ((statement->type == AST_SUB_DECLARATION ||
                 statement->type == AST_FUNCTION_DECLARATION) &&
                ascii_equal(statement->text, statement->text_length,
                            codegen->bytecode.procedures[i].name,
                            codegen->bytecode.procedures[i].name_length)) {
                break;
            }
            statement = statement->next;
        }
        if (statement == (const AST_NODE *)0) {
            codegen_fail(&context, CODEGEN_ERROR_INVALID_AST, program);
            break;
        }
        context.current_procedure = i;
        context.next_temporary = 0UL;
        body = statement->first_child;
        while (body != (const AST_NODE *)0 && body->type == AST_PARAMETER) {
            body = body->next;
        }
        if (body == (const AST_NODE *)0 || body->type != AST_BLOCK) {
            codegen_fail(&context, CODEGEN_ERROR_INVALID_AST, statement);
            break;
        }
        context.active_procedure_body = body;
        codegen->bytecode.procedures[i].entry =
            codegen->bytecode.instruction_count;
        if (codegen->bytecode.procedures[i].is_function) {
            (void)emit(&context, BC_DECLARE_SCALAR, statement, 0L,
                       B32_STORAGE_LOCAL,
                       (unsigned long)codegen->bytecode.procedures[i].return_type,
                       codegen->bytecode.procedures[i].name,
                       codegen->bytecode.procedures[i].name_length);
        }
        if (!compile_block(&context, body)) {
            break;
        }
        if (codegen->bytecode.procedures[i].is_function) {
            (void)emit(&context, BC_LOAD_VARIABLE, statement, 0L,
                       B32_STORAGE_LOCAL, 0UL,
                       codegen->bytecode.procedures[i].name,
                       codegen->bytecode.procedures[i].name_length);
            (void)emit_simple(&context, BC_RETURN_FUNCTION, statement);
        } else {
            (void)emit_simple(&context, BC_RETURN_SUB, statement);
        }
    }
    context.current_procedure = B32_NO_PROCEDURE;
    context.active_procedure_body = (const AST_NODE *)0;

    if (codegen->error == CODEGEN_ERROR_NONE) {
        resolve_patches(&context);
    }
    free_internal_tables(&context);
    free_data_labels(&context);
    return codegen->error == CODEGEN_ERROR_NONE;
}

void codegen_destroy(CODEGEN *codegen)
{
    unsigned long i;
    unsigned long j;

    if (codegen == (CODEGEN *)0) {
        return;
    }
    for (i = 0UL; i < codegen->bytecode.instruction_count; i++) {
        b32_memory_free(codegen->bytecode.instructions[i].text);
    }
    b32_memory_free(codegen->bytecode.instructions);
    for (i = 0UL; i < codegen->bytecode.procedure_count; i++) {
        b32_memory_free(codegen->bytecode.procedures[i].name);
        if (codegen->bytecode.procedures[i].parameters !=
            (B32_PARAMETER_INFO *)0) {
            for (j = 0UL;
                 j < codegen->bytecode.procedures[i].parameter_count; j++) {
                b32_memory_free(
                    codegen->bytecode.procedures[i].parameters[j].name);
            }
        }
        b32_memory_free(codegen->bytecode.procedures[i].parameters);
    }
    b32_memory_free(codegen->bytecode.procedures);
    if (codegen->bytecode.data_items != (B32_DATA_ITEM *)0) {
        for (i = 0UL; i < codegen->bytecode.data_count; i++) {
            b32_memory_free(codegen->bytecode.data_items[i].text);
        }
    }
    b32_memory_free(codegen->bytecode.data_items);
    memset(codegen, 0, sizeof(CODEGEN));
}

const char *codegen_error_string(CODEGEN_ERROR error)
{
    switch (error) {
        case CODEGEN_ERROR_NONE: return "no code generation error";
        case CODEGEN_ERROR_OUT_OF_MEMORY: return "out of memory";
        case CODEGEN_ERROR_INVALID_AST: return "invalid AST structure";
        case CODEGEN_ERROR_UNSUPPORTED_NODE: return "unsupported AST node";
        case CODEGEN_ERROR_UNDEFINED_PROCEDURE: return "undefined procedure";
        case CODEGEN_ERROR_UNDEFINED_LABEL: return "undefined label";
        case CODEGEN_ERROR_DUPLICATE_LABEL: return "duplicate label";
        case CODEGEN_ERROR_INVALID_CONTROL_FLOW: return "invalid control flow";
        default: return "unknown code generation error";
    }
}

const char *b32_opcode_name(B32_OPCODE opcode)
{
    switch (opcode) {
        case BC_NOP: return "NOP";
        case BC_STATEMENT_BEGIN: return "STATEMENT_BEGIN";
        case BC_STATEMENT_END: return "STATEMENT_END";
        case BC_HALT: return "HALT";
        case BC_STOP: return "STOP";
        case BC_PUSH_I32: return "PUSH_I32";
        case BC_PUSH_STRING: return "PUSH_STRING";
        case BC_LOAD_VARIABLE: return "LOAD_VARIABLE";
        case BC_STORE_VARIABLE: return "STORE_VARIABLE";
        case BC_LOAD_ARRAY: return "LOAD_ARRAY";
        case BC_STORE_ARRAY: return "STORE_ARRAY";
        case BC_PUSH_ARRAY_REFERENCE: return "PUSH_ARRAY_REFERENCE";
        case BC_DECLARE_SCALAR: return "DECLARE_SCALAR";
        case BC_DECLARE_ARRAY: return "DECLARE_ARRAY";
        case BC_LOAD_TEMPORARY: return "LOAD_TEMPORARY";
        case BC_STORE_TEMPORARY: return "STORE_TEMPORARY";
        case BC_POP: return "POP";
        case BC_DUPLICATE: return "DUPLICATE";
        case BC_SWAP: return "SWAP";
        case BC_ADD: return "ADD";
        case BC_SUBTRACT: return "SUBTRACT";
        case BC_MULTIPLY: return "MULTIPLY";
        case BC_DIVIDE: return "DIVIDE";
        case BC_MODULO: return "MODULO";
        case BC_POWER: return "POWER";
        case BC_NEGATE: return "NEGATE";
        case BC_LOGICAL_NOT: return "LOGICAL_NOT";
        case BC_LOGICAL_AND: return "LOGICAL_AND";
        case BC_LOGICAL_OR: return "LOGICAL_OR";
        case BC_LOGICAL_XOR: return "LOGICAL_XOR";
        case BC_EQUAL: return "EQUAL";
        case BC_NOT_EQUAL: return "NOT_EQUAL";
        case BC_LESS: return "LESS";
        case BC_GREATER: return "GREATER";
        case BC_LESS_EQUAL: return "LESS_EQUAL";
        case BC_GREATER_EQUAL: return "GREATER_EQUAL";
        case BC_JUMP: return "JUMP";
        case BC_JUMP_IF_FALSE: return "JUMP_IF_FALSE";
        case BC_JUMP_IF_TRUE: return "JUMP_IF_TRUE";
        case BC_GOSUB: return "GOSUB";
        case BC_RETURN_GOSUB: return "RETURN_GOSUB";
        case BC_RETURN_CONTEXT: return "RETURN_CONTEXT";
        case BC_RETURN_SUB: return "RETURN_SUB";
        case BC_RETURN_FUNCTION: return "RETURN_FUNCTION";
        case BC_CALL_SUB: return "CALL_SUB";
        case BC_CALL_FUNCTION: return "CALL_FUNCTION";
        case BC_PRINT_VALUE: return "PRINT_VALUE";
        case BC_PRINT_NEWLINE: return "PRINT_NEWLINE";
        case BC_INPUT_VALUE: return "INPUT_VALUE";
        case BC_CLEAR_SCREEN: return "CLEAR_SCREEN";
        case BC_LOCATE: return "LOCATE";
        case BC_SET_COLOR: return "SET_COLOR";
        case BC_SCREEN_WIDTH: return "SCREEN_WIDTH";
        case BC_SCREEN_HEIGHT: return "SCREEN_HEIGHT";
        case BC_CALL_INTRINSIC: return "CALL_INTRINSIC";
        case BC_READ_DATA: return "READ_DATA";
        case BC_RESTORE_DATA: return "RESTORE_DATA";
        case BC_RANDOMIZE: return "RANDOMIZE";
        case BC_OPEN_FILE: return "OPEN_FILE";
        case BC_CLOSE_FILE: return "CLOSE_FILE";
        case BC_GET_VALUE: return "GET_VALUE";
        case BC_PUT_VALUE: return "PUT_VALUE";
        case BC_EOF_FILE: return "EOF_FILE";
        case BC_SET_ERROR_HANDLER: return "SET_ERROR_HANDLER";
        case BC_LOAD_ERR: return "LOAD_ERR";
        case BC_LOAD_ERR_STRING: return "LOAD_ERR_STRING";
        case BC_RESUME: return "RESUME";
        case BC_RESUME_NEXT: return "RESUME_NEXT";
        case BC_RESUME_TO: return "RESUME_TO";
        default: return "UNKNOWN_OPCODE";
    }
}
