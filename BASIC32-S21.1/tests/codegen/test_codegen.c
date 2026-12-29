#include <stdio.h>
#include <string.h>

#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "codegen.h"

static unsigned long tests_run = 0UL;
static unsigned long failures = 0UL;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int build_program(const char *name, const char *source,
                         PARSER *parser, AST_NODE **program,
                         SEMANTIC *semantic, CODEGEN *codegen)
{
    parser_init(parser, source);
    *program = (AST_NODE *)0;
    if (!parser_parse(parser, program)) {
        printf("  parser error at %lu:%lu: %s (received %s)\n",
               parser->error_line, parser->error_column,
               parser_error_string(parser->error),
               lexer_token_name(parser->received_token));
        fail_test(name, "source did not parse");
        parser_destroy(parser);
        return 0;
    }
    semantic_init(semantic);
    if (!semantic_analyze(semantic, *program)) {
        printf("  semantic error at %lu:%lu: %s\n",
               semantic->error_line, semantic->error_column,
               semantic_error_string(semantic->error));
        fail_test(name, "source failed semantic analysis");
        semantic_destroy(semantic);
        ast_destroy(*program);
        parser_destroy(parser);
        *program = (AST_NODE *)0;
        return 0;
    }
    codegen_init(codegen);
    if (!codegen_generate(codegen, *program)) {
        printf("  codegen error at %lu:%lu: %s\n",
               codegen->error_line, codegen->error_column,
               codegen_error_string(codegen->error));
        fail_test(name, "valid source failed code generation");
        codegen_destroy(codegen);
        semantic_destroy(semantic);
        ast_destroy(*program);
        parser_destroy(parser);
        *program = (AST_NODE *)0;
        return 0;
    }
    return 1;
}

static void cleanup_program(PARSER *parser, AST_NODE *program,
                            SEMANTIC *semantic, CODEGEN *codegen)
{
    codegen_destroy(codegen);
    semantic_destroy(semantic);
    ast_destroy(program);
    parser_destroy(parser);
}

static unsigned long count_opcode(const CODEGEN *codegen, B32_OPCODE opcode)
{
    unsigned long i;
    unsigned long count;

    count = 0UL;
    for (i = 0UL; i < codegen->bytecode.instruction_count; i++) {
        if (codegen->bytecode.instructions[i].opcode == opcode) {
            count++;
        }
    }
    return count;
}

static unsigned long find_opcode(const CODEGEN *codegen, B32_OPCODE opcode)
{
    unsigned long i;

    for (i = 0UL; i < codegen->bytecode.instruction_count; i++) {
        if (codegen->bytecode.instructions[i].opcode == opcode) {
            return i;
        }
    }
    return codegen->bytecode.instruction_count;
}

static int all_jumps_resolved(const CODEGEN *codegen)
{
    unsigned long i;
    B32_OPCODE opcode;

    for (i = 0UL; i < codegen->bytecode.instruction_count; i++) {
        opcode = codegen->bytecode.instructions[i].opcode;
        if (opcode == BC_JUMP || opcode == BC_JUMP_IF_FALSE ||
            opcode == BC_JUMP_IF_TRUE || opcode == BC_GOSUB ||
            opcode == BC_SET_ERROR_HANDLER || opcode == BC_RESUME_TO) {
            if (codegen->bytecode.instructions[i].operand >=
                codegen->bytecode.instruction_count) {
                return 0;
            }
        }
    }
    return 1;
}

static void test_literals_and_arithmetic(void)
{
    static const char source[] =
        "A = 10 + 20 * 3\n"
        "PRINT A\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long multiply_pos;
    unsigned long add_pos;

    tests_run++;
    if (!build_program("literals and arithmetic", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    multiply_pos = find_opcode(&codegen, BC_MULTIPLY);
    add_pos = find_opcode(&codegen, BC_ADD);
    if (multiply_pos >= add_pos || add_pos >= codegen.bytecode.instruction_count) {
        fail_test("literals and arithmetic", "operator evaluation order is incorrect");
    }
    if (count_opcode(&codegen, BC_PUSH_I32) != 3UL ||
        count_opcode(&codegen, BC_STORE_VARIABLE) != 1UL ||
        count_opcode(&codegen, BC_PRINT_VALUE) != 1UL) {
        fail_test("literals and arithmetic", "expected instruction sequence was not generated");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_string_literals_and_concat(void)
{
    static const char source[] =
        "NOME$ = \"ANA\" + \" SILVA\"\n"
        "PRINT NOME$\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("string literals and concat", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    {
        unsigned long i;
        int found_first_string;
        found_first_string = 0;
        for (i = 0UL; i < codegen.bytecode.instruction_count; i++) {
            if (codegen.bytecode.instructions[i].opcode == BC_PUSH_STRING &&
                codegen.bytecode.instructions[i].text != (char *)0) {
                found_first_string =
                    (strcmp(codegen.bytecode.instructions[i].text,
                            "\"ANA\"") == 0);
                break;
            }
        }
        if (count_opcode(&codegen, BC_PUSH_STRING) != 2UL ||
            count_opcode(&codegen, BC_ADD) != 1UL || !found_first_string) {
            fail_test("string literals and concat", "string constants were not preserved");
        }
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_if_else_patches(void)
{
    static const char source[] =
        "A = 1\n"
        "IF A = 1 THEN\n"
        " PRINT \"YES\"\n"
        "ELSE\n"
        " PRINT \"NO\"\n"
        "END IF\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("IF/ELSE", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_JUMP_IF_FALSE) != 1UL ||
        count_opcode(&codegen, BC_JUMP) != 1UL || !all_jumps_resolved(&codegen)) {
        fail_test("IF/ELSE", "conditional branch targets are not valid");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_for_loop_and_exit(void)
{
    static const char source[] =
        "FOR I = 1 TO 10 STEP 2\n"
        " IF I = 5 THEN EXIT FOR\n"
        "NEXT I\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("FOR loop and EXIT", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_LOAD_TEMPORARY) < 3UL ||
        count_opcode(&codegen, BC_STORE_TEMPORARY) != 2UL ||
        !all_jumps_resolved(&codegen)) {
        fail_test("FOR loop and EXIT", "FOR control instructions were not generated correctly");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_while_and_do_loops(void)
{
    static const char source[] =
        "A = 0\n"
        "WHILE A < 3\n"
        " A = A + 1\n"
        "WEND\n"
        "DO\n"
        " A = A - 1\n"
        "LOOP UNTIL A = 0\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("WHILE and DO loops", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_JUMP_IF_FALSE) < 1UL ||
        count_opcode(&codegen, BC_JUMP_IF_TRUE) < 1UL ||
        count_opcode(&codegen, BC_JUMP) < 2UL || !all_jumps_resolved(&codegen)) {
        fail_test("WHILE and DO loops", "loop back edges or exits are missing");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_array_instructions(void)
{
    static const char source[] =
        "DIM VALUES(5) AS INTEGER\n"
        "VALUES(0) = 42\n"
        "A = VALUES(0)\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("array instructions", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_DECLARE_ARRAY) != 1UL ||
        count_opcode(&codegen, BC_STORE_ARRAY) != 1UL ||
        count_opcode(&codegen, BC_LOAD_ARRAY) != 1UL) {
        fail_test("array instructions", "array bytecode is incomplete");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_do_while_and_get_array(void)
{
    static const char source[] =
        "DIM VALUES(3)\n"
        "OPEN \"DATA.BIN\" FOR BINARY AS #1\n"
        "DO\n"
        " VALUES(0) = 1\n"
        "LOOP WHILE VALUES(0) < 2\n"
        "GET #1, 4, VALUES(1)\n"
        "CLOSE #1\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("DO WHILE and GET array", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_JUMP_IF_TRUE) < 1UL ||
        count_opcode(&codegen, BC_SWAP) != 1UL ||
        count_opcode(&codegen, BC_STORE_ARRAY) < 2UL ||
        !all_jumps_resolved(&codegen)) {
        fail_test("DO WHILE and GET array", "post-test loop or array GET bytecode is incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_string_function_return_type(void)
{
    static const char source[] =
        "FUNCTION GREET$(NAME$) AS STRING\n"
        " GREET$ = \"HELLO \" + NAME$\n"
        "END FUNCTION\n"
        "RESULT$ = GREET$(\"ANA\")\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("string function return type", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (codegen.bytecode.procedure_count != 1UL ||
        codegen.bytecode.procedures[0].return_type != B32_TYPE_STRING ||
        count_opcode(&codegen, BC_RETURN_FUNCTION) != 1UL) {
        fail_test("string function return type", "STRING return metadata is incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_sub_and_function_calls(void)
{
    static const char source[] =
        "FUNCTION SUM(A, B) AS INTEGER\n"
        " SUM = A + B\n"
        "END FUNCTION\n"
        "SUB SHOW(V)\n"
        " PRINT V\n"
        "END SUB\n"
        "X = SUM(10, 20)\n"
        "CALL SHOW(X)\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long function_calls;
    unsigned long sub_calls;

    tests_run++;
    if (!build_program("SUB and FUNCTION calls", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    function_calls = count_opcode(&codegen, BC_CALL_FUNCTION);
    sub_calls = count_opcode(&codegen, BC_CALL_SUB);
    if (codegen.bytecode.procedure_count != 2UL ||
        function_calls != 1UL || sub_calls != 1UL ||
        count_opcode(&codegen, BC_RETURN_FUNCTION) != 1UL ||
        count_opcode(&codegen, BC_RETURN_SUB) != 1UL ||
        codegen.bytecode.procedures[0].entry >= codegen.bytecode.instruction_count) {
        fail_test("SUB and FUNCTION calls", "procedure table or call instructions are incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_array_parameter_reference(void)
{
    static const char source[] =
        "DIM V(3)\n"
        "SUB CHANGE(A())\n"
        " A(0) = 9\n"
        "END SUB\n"
        "CALL CHANGE(V)\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("array parameter by reference", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_PUSH_ARRAY_REFERENCE) != 1UL ||
        !codegen.bytecode.procedures[0].parameters[0].is_array) {
        fail_test("array parameter by reference", "array reference argument was not encoded");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_labels_goto_and_gosub(void)
{
    static const char source[] =
        "GOTO START\n"
        "GOSUB 100\n"
        "END\n"
        "START: PRINT \"OK\"\n"
        "100: RETURN\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("labels GOTO GOSUB", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_GOSUB) != 1UL ||
        count_opcode(&codegen, BC_RETURN_CONTEXT) != 1UL ||
        count_opcode(&codegen, BC_JUMP) < 1UL || !all_jumps_resolved(&codegen)) {
        fail_test("labels GOTO GOSUB", "label references were not patched");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_select_case(void)
{
    static const char source[] =
        "A = 2\n"
        "SELECT CASE A\n"
        "CASE 1\n"
        " PRINT 10\n"
        "CASE 2, 3\n"
        " PRINT 20\n"
        "CASE 4 TO 8\n"
        " PRINT 40\n"
        "CASE IS >= 10\n"
        " PRINT 100\n"
        "CASE ELSE\n"
        " PRINT 0\n"
        "END SELECT\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("SELECT CASE", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_STORE_TEMPORARY) < 1UL ||
        count_opcode(&codegen, BC_LOAD_TEMPORARY) < 6UL ||
        count_opcode(&codegen, BC_EQUAL) != 3UL ||
        count_opcode(&codegen, BC_GREATER_EQUAL) != 2UL ||
        count_opcode(&codegen, BC_LESS_EQUAL) != 1UL ||
        count_opcode(&codegen, BC_LOGICAL_AND) != 1UL ||
        !all_jumps_resolved(&codegen)) {
        fail_test("SELECT CASE", "exact, range, or relational CASE dispatch is incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_print_input_and_video(void)
{
    static const char source[] =
        "INPUT \"AGE?\"; AGE\n"
        "LINE INPUT TEXT$\n"
        "PRINT \"AGE=\"; AGE\n"
        "CLS\n"
        "COLOR 14, 1\n"
        "LOCATE 2, 10\n"
        "PRINT SCREENWIDTH()\n"
        "PRINT SCREENHEIGHT()\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("console and video instructions", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_INPUT_VALUE) != 2UL ||
        count_opcode(&codegen, BC_PRINT_VALUE) != 4UL ||
        count_opcode(&codegen, BC_CLEAR_SCREEN) != 1UL ||
        count_opcode(&codegen, BC_SET_COLOR) != 1UL ||
        count_opcode(&codegen, BC_LOCATE) != 1UL ||
        count_opcode(&codegen, BC_SCREEN_WIDTH) != 1UL ||
        count_opcode(&codegen, BC_SCREEN_HEIGHT) != 1UL) {
        fail_test("console and video instructions", "console/video opcodes are missing");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_file_instructions(void)
{
    static const char source[] =
        "OPEN \"DATA.TXT\" FOR OUTPUT AS #1\n"
        "PRINT #1,\n"
        "PRINT #1, \"HELLO\"\n"
        "CLOSE #1\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("file instructions", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_OPEN_FILE) != 1UL ||
        count_opcode(&codegen, BC_PRINT_VALUE) != 1UL ||
        count_opcode(&codegen, BC_PRINT_NEWLINE) != 1UL ||
        count_opcode(&codegen, BC_CLOSE_FILE) != 1UL ||
        codegen.bytecode.instructions[
            find_opcode(&codegen, BC_PRINT_NEWLINE)].operand != 1UL ||
        (codegen.bytecode.instructions[
            find_opcode(&codegen, BC_PRINT_NEWLINE)].auxiliary &
            B32_PRINT_TO_FILE) == 0UL) {
        fail_test("file instructions", "file-system opcodes are missing");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_error_handler_patching(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLE_ERROR\n"
        "A = 10\n"
        "END\n"
        "HANDLE_ERROR: PRINT ERR\n"
        "RESUME NEXT\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("error handler", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_SET_ERROR_HANDLER) != 1UL ||
        count_opcode(&codegen, BC_RESUME_NEXT) != 1UL ||
        !all_jumps_resolved(&codegen)) {
        fail_test("error handler", "error-handler address was not patched");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_global_alias_storage(void)
{
    static const char source[] =
        "TOTAL = 10\n"
        "SUB INC\n"
        " GLOBAL TOTAL\n"
        " TOTAL = TOTAL + 1\n"
        "END SUB\n"
        "CALL INC\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long i;
    int global_load_found;
    int global_store_found;

    tests_run++;
    if (!build_program("GLOBAL alias storage", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    global_load_found = 0;
    global_store_found = 0;
    for (i = 0UL; i < codegen.bytecode.instruction_count; i++) {
        if (codegen.bytecode.instructions[i].text != (char *)0 &&
            strcmp(codegen.bytecode.instructions[i].text, "TOTAL") == 0) {
            if (codegen.bytecode.instructions[i].opcode == BC_LOAD_VARIABLE &&
                codegen.bytecode.instructions[i].auxiliary == B32_STORAGE_GLOBAL) {
                global_load_found = 1;
            }
            if (codegen.bytecode.instructions[i].opcode == BC_STORE_VARIABLE &&
                codegen.bytecode.instructions[i].auxiliary == B32_STORAGE_GLOBAL) {
                global_store_found = 1;
            }
        }
    }
    if (!global_load_found || !global_store_found) {
        fail_test("GLOBAL alias storage", "GLOBAL alias did not use global storage class");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_bytecode_owns_text(void)
{
    char source[128];
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long i;
    int found;

    tests_run++;
    strcpy(source, "PRINT \"PERSISTENT\"\n");
    if (!build_program("bytecode owns text", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    ast_destroy(program);
    program = (AST_NODE *)0;
    parser_destroy(&parser);
    semantic_destroy(&semantic);
    memset(source, 'X', strlen(source));
    found = 0;
    for (i = 0UL; i < codegen.bytecode.instruction_count; i++) {
        if (codegen.bytecode.instructions[i].opcode == BC_PUSH_STRING &&
            codegen.bytecode.instructions[i].text != (char *)0 &&
            strcmp(codegen.bytecode.instructions[i].text,
                   "\"PERSISTENT\"") == 0) {
            found = 1;
        }
    }
    if (!found) {
        fail_test("bytecode owns text", "bytecode retained a borrowed source pointer");
    }
    codegen_destroy(&codegen);
}

static void test_data_read_and_restore_codegen(void)
{
    static const char source[] =
        "START:\n"
        "DATA 10, -20, \"THREE\"\n"
        "READ A, B, C$\n"
        "RESTORE START\n"
        "READ D\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long restore_index;
    int found_string;
    unsigned long i;

    tests_run++;
    if (!build_program("DATA READ RESTORE codegen", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    restore_index = find_opcode(&codegen, BC_RESTORE_DATA);
    found_string = 0;
    for (i = 0UL; i < codegen.bytecode.data_count; i++) {
        if (codegen.bytecode.data_items[i].type == B32_TYPE_STRING &&
            codegen.bytecode.data_items[i].text_length == 5UL &&
            memcmp(codegen.bytecode.data_items[i].text, "THREE", 5U) == 0) {
            found_string = 1;
        }
    }
    if (codegen.bytecode.data_count != 3UL ||
        count_opcode(&codegen, BC_READ_DATA) != 4UL ||
        count_opcode(&codegen, BC_RESTORE_DATA) != 1UL ||
        restore_index >= codegen.bytecode.instruction_count ||
        codegen.bytecode.instructions[restore_index].operand != 0UL ||
        !found_string) {
        fail_test("DATA READ RESTORE codegen",
                  "data pool, READ instructions or RESTORE position is incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_return_context_inside_sub(void)
{
    static const char source[] =
        "SUB WORK\n"
        " GOSUB HELPER\n"
        " RETURN\n"
        "HELPER: PRINT \"DONE\"\n"
        " RETURN\n"
        "END SUB\n"
        "CALL WORK\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("RETURN context inside SUB", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (count_opcode(&codegen, BC_GOSUB) != 1UL ||
        count_opcode(&codegen, BC_RETURN_CONTEXT) != 2UL ||
        count_opcode(&codegen, BC_RETURN_SUB) != 1UL ||
        !all_jumps_resolved(&codegen)) {
        fail_test("RETURN context inside SUB", "GOSUB and procedure returns were not distinguished");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_minimum_integer_literal(void)
{
    static const char source[] = "MINIMUM = -2147483648\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;
    unsigned long i;
    int found;

    tests_run++;
    if (!build_program("minimum signed integer", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    found = 0;
    for (i = 0UL; i < codegen.bytecode.instruction_count; i++) {
        if (codegen.bytecode.instructions[i].opcode == BC_PUSH_I32 &&
            codegen.bytecode.instructions[i].integer == (-2147483647L - 1L)) {
            found = 1;
        }
    }
    if (!found) {
        fail_test("minimum signed integer", "INT32 minimum was not encoded correctly");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

static void test_undefined_label_is_reported(void)
{
    static const char source[] = "GOTO MISSING_LABEL\n";
    PARSER parser;
    AST_NODE *program;
    CODEGEN codegen;
    int result;

    tests_run++;
    parser_init(&parser, source);
    program = (AST_NODE *)0;
    if (!parser_parse(&parser, &program)) {
        fail_test("undefined label", "source did not parse");
        parser_destroy(&parser);
        return;
    }
    codegen_init(&codegen);
    result = codegen_generate(&codegen, program);
    if (result || codegen.error != CODEGEN_ERROR_UNDEFINED_LABEL) {
        fail_test("undefined label", "unresolved label was not diagnosed");
    }
    codegen_destroy(&codegen);
    ast_destroy(program);
    parser_destroy(&parser);
}

static void test_opcode_names_and_halt(void)
{
    static const char source[] = "END\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    CODEGEN codegen;

    tests_run++;
    if (!build_program("opcode names and HALT", source, &parser,
                       &program, &semantic, &codegen)) {
        return;
    }
    if (codegen.bytecode.instructions[
            codegen.bytecode.instruction_count - 1UL].opcode != BC_HALT ||
        strcmp(b32_opcode_name(BC_PUSH_I32), "PUSH_I32") != 0) {
        fail_test("opcode names and HALT", "opcode name or program terminator is incorrect");
    }
    cleanup_program(&parser, program, &semantic, &codegen);
}

int main(void)
{
    test_literals_and_arithmetic();
    test_string_literals_and_concat();
    test_if_else_patches();
    test_for_loop_and_exit();
    test_while_and_do_loops();
    test_array_instructions();
    test_do_while_and_get_array();
    test_string_function_return_type();
    test_sub_and_function_calls();
    test_array_parameter_reference();
    test_labels_goto_and_gosub();
    test_select_case();
    test_print_input_and_video();
    test_file_instructions();
    test_error_handler_patching();
    test_global_alias_storage();
    test_bytecode_owns_text();
    test_data_read_and_restore_codegen();
    test_return_context_inside_sub();
    test_minimum_integer_literal();
    test_undefined_label_is_reported();
    test_opcode_names_and_halt();

    if (failures != 0UL) {
        printf("FAIL: %lu of %lu codegen test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %lu codegen test groups completed.\n", tests_run);
    return 0;
}
