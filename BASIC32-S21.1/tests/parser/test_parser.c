#include <stdio.h>
#include <string.h>

#include "parser.h"

static int failures = 0;
static int tests_run = 0;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static unsigned long count_children(const AST_NODE *node)
{
    unsigned long count;
    const AST_NODE *child;

    count = 0UL;
    if (node == (const AST_NODE *)0) {
        return count;
    }
    child = node->first_child;
    while (child != (const AST_NODE *)0) {
        count++;
        child = child->next;
    }
    return count;
}

static AST_NODE *program_block(AST_NODE *program)
{
    if (program == (AST_NODE *)0 ||
        program->first_child == (AST_NODE *)0) {
        return (AST_NODE *)0;
    }
    return program->first_child;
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

static int parse_success(const char *name, const char *source,
                         AST_NODE **program_out, PARSER *parser_out)
{
    PARSER parser;
    AST_NODE *program;

    tests_run++;
    parser_init(&parser, source);
    program = (AST_NODE *)0;
    if (!parser_parse(&parser, &program)) {
        printf("  parser error at %lu:%lu: %s (received %s)\n",
               parser.error_line, parser.error_column,
               parser_error_string(parser.error),
               lexer_token_name(parser.received_token));
        fail_test(name, "valid source was rejected");
        parser_destroy(&parser);
        return 0;
    }

    if (program == (AST_NODE *)0 || program->type != AST_PROGRAM) {
        fail_test(name, "parser did not return AST_PROGRAM");
        ast_destroy(program);
        parser_destroy(&parser);
        return 0;
    }

    if (program_out != (AST_NODE **)0) {
        *program_out = program;
    } else {
        ast_destroy(program);
    }
    if (parser_out != (PARSER *)0) {
        *parser_out = parser;
    } else {
        parser_destroy(&parser);
    }
    return 1;
}

static void parse_failure(const char *name, const char *source,
                          PARSER_ERROR expected_error)
{
    PARSER parser;
    AST_NODE *program;
    int result;

    tests_run++;
    parser_init(&parser, source);
    program = (AST_NODE *)0;
    result = parser_parse(&parser, &program);
    if (result) {
        fail_test(name, "invalid source was accepted");
        ast_destroy(program);
    } else if (parser.error != expected_error) {
        printf("  expected error %s, received %s at %lu:%lu\n",
               parser_error_string(expected_error),
               parser_error_string(parser.error),
               parser.error_line, parser.error_column);
        fail_test(name, "parser returned an unexpected error category");
    }
    parser_destroy(&parser);
}

static void test_empty_program(void)
{
    AST_NODE *program;

    if (!parse_success("empty program", "", &program, (PARSER *)0)) {
        return;
    }
    if (count_children(program) != 1UL ||
        count_children(program_block(program)) != 0UL) {
        fail_test("empty program", "empty AST structure is incorrect");
    }
    ast_destroy(program);
}

static void test_assignment_and_precedence(void)
{
    static const char source[] = "TOTAL = 10 + 2 * 3 ^ 2\n";
    AST_NODE *program;
    AST_NODE *statement;
    AST_NODE *right;

    if (!parse_success("assignment and precedence", source,
                       &program, (PARSER *)0)) {
        return;
    }
    statement = child_at(program_block(program), 0UL);
    right = child_at(statement, 1UL);
    if (statement == (AST_NODE *)0 || statement->type != AST_ASSIGN ||
        right == (AST_NODE *)0 || right->type != AST_BINARY_EXPRESSION ||
        right->operation != TOK_PLUS ||
        child_at(right, 1UL)->operation != TOK_MULTIPLY ||
        child_at(child_at(right, 1UL), 1UL)->operation != TOK_POWER) {
        fail_test("assignment and precedence", "expression precedence AST is incorrect");
    }
    ast_destroy(program);
}

static void test_print_and_input(void)
{
    static const char source[] =
        "PRINT \"VALUE=\"; VALUE, OTHER;\n"
        "INPUT \"NAME? \"; NAME$\n"
        "LINE INPUT TEXT$\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *print_node;

    if (!parse_success("print and input", source, &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    print_node = child_at(block, 0UL);
    if (count_children(block) != 3UL || print_node->type != AST_PRINT ||
        count_children(print_node) != 3UL ||
        child_at(print_node, 0UL)->flags != AST_SEPARATOR_SEMICOLON ||
        child_at(print_node, 1UL)->flags != AST_SEPARATOR_COMMA ||
        child_at(block, 1UL)->type != AST_INPUT ||
        child_at(block, 2UL)->type != AST_LINE_INPUT) {
        fail_test("print and input", "I/O AST structure is incorrect");
    }
    ast_destroy(program);
}

static void test_if_block_and_inline(void)
{
    static const char source[] =
        "IF A > 10 THEN\n"
        "  PRINT \"BIG\"\n"
        "ELSE\n"
        "  PRINT \"SMALL\"\n"
        "END IF\n"
        "IF B THEN PRINT B ELSE PRINT 0\n"
        "IF C THEN PRINT \"T1\": PRINT \"T2\" ELSE PRINT \"E1\": PRINT \"E2\"\n"
        "PRINT \"AFTER\"\n"
        "END\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *first_if;
    AST_NODE *second_if;
    AST_NODE *third_if;

    if (!parse_success("if block and inline", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    first_if = child_at(block, 0UL);
    second_if = child_at(block, 1UL);
    third_if = child_at(block, 2UL);
    if (count_children(block) != 5UL || first_if->type != AST_IF ||
        count_children(first_if) != 3UL ||
        second_if->type != AST_IF || count_children(second_if) != 3UL ||
        third_if->type != AST_IF || count_children(third_if) != 3UL ||
        child_at(third_if, 1UL)->type != AST_BLOCK ||
        count_children(child_at(third_if, 1UL)) != 2UL ||
        child_at(third_if, 2UL)->type != AST_BLOCK ||
        count_children(child_at(third_if, 2UL)) != 2UL ||
        child_at(block, 3UL)->type != AST_PRINT ||
        child_at(block, 4UL)->type != AST_END) {
        fail_test("if block and inline", "inline IF consumed following lines or lost colon statements");
    }
    ast_destroy(program);
}

static void test_loops(void)
{
    static const char source[] =
        "FOR I = 1 TO 10 STEP 2\n"
        "  PRINT I\n"
        "NEXT i\n"
        "WHILE I < 20\n"
        "  I = I + 1\n"
        "WEND\n"
        "DO\n"
        "  I = I - 1\n"
        "LOOP UNTIL I = 0\n";
    AST_NODE *program;
    AST_NODE *block;

    if (!parse_success("loops", source, &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (count_children(block) != 3UL ||
        child_at(block, 0UL)->type != AST_FOR ||
        child_at(block, 1UL)->type != AST_WHILE ||
        child_at(block, 2UL)->type != AST_DO) {
        fail_test("loops", "loop AST structure is incorrect");
    }
    ast_destroy(program);
}


static void test_line_numbered_loop_terminators(void)
{
    static const char source[] =
        "10 FOR Y = 0 TO 1\n"
        "20 FOR X = 0 TO 2\n"
        "30 PRINT X; \",\"; Y; \";\"\n"
        "40 NEXT X\n"
        "50 NEXT Y\n"
        "60 WHILE Y < 2\n"
        "70 Y = Y + 1\n"
        "80 WEND\n"
        "90 DO\n"
        "100 Y = Y - 1\n"
        "110 LOOP UNTIL Y = 0\n"
        "120 END\n";
    AST_NODE *program;

    if (!parse_success("line-numbered loop terminators", source,
                       &program, (PARSER *)0)) {
        return;
    }
    ast_destroy(program);
}

static void test_dim_and_global(void)
{
    static const char source[] =
        "DIM VALUES(100) AS INTEGER, NAMES$(20) AS STRING\n"
        "GLOBAL TOTAL, TITLE$\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *dim;
    AST_NODE *first_item;
    AST_NODE *second_item;

    if (!parse_success("dim and global", source, &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    dim = child_at(block, 0UL);
    first_item = child_at(dim, 0UL);
    second_item = child_at(dim, 1UL);
    if (count_children(block) != 2UL || dim->type != AST_DIM ||
        count_children(dim) != 2UL ||
        (first_item->flags & 1) == 0 ||
        first_item->operation != TOK_INTEGER ||
        (second_item->flags & 1) == 0 ||
        second_item->operation != TOK_STRING ||
        child_at(block, 1UL)->type != AST_GLOBAL) {
        fail_test("dim and global", "declaration AST is incorrect");
    }
    ast_destroy(program);
}

static void test_sub_function_and_call(void)
{
    static const char source[] =
        "SUB SHOW(VALUE, ITEMS())\n"
        "  PRINT VALUE\n"
        "END SUB\n"
        "FUNCTION SUM(A, B) AS INTEGER\n"
        "  SUM = A + B\n"
        "END FUNCTION\n"
        "CALL SHOW(10, DATA_ARRAY)\n"
        "RESULT = SUM(2, 3)\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *sub_node;
    AST_NODE *function_node;

    if (!parse_success("sub function and call", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    sub_node = child_at(block, 0UL);
    function_node = child_at(block, 1UL);
    if (count_children(block) != 4UL ||
        sub_node->type != AST_SUB_DECLARATION || sub_node->number != 2UL ||
        function_node->type != AST_FUNCTION_DECLARATION ||
        function_node->operation != TOK_INTEGER ||
        child_at(block, 2UL)->type != AST_CALL_STATEMENT ||
        child_at(block, 3UL)->type != AST_ASSIGN ||
        child_at(child_at(child_at(block, 3UL), 1UL), 0UL)->type != AST_INTEGER_LITERAL) {
        fail_test("sub function and call", "subprogram AST structure is incorrect");
    }
    if ((child_at(sub_node, 1UL)->flags & 1) == 0) {
        fail_test("sub function and call", "array parameter was not marked as an array");
    }
    ast_destroy(program);
}

static void test_labels_and_branches(void)
{
    static const char source[] =
        "10 PRINT 1\n"
        "20 GOSUB 100\n"
        "30 GOTO FINISH\n"
        "100: RETURN\n"
        "FINISH: END\n";
    AST_NODE *program;
    AST_NODE *block;

    if (!parse_success("labels and branches", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (count_children(block) != 10UL ||
        child_at(block, 0UL)->type != AST_LABEL ||
        child_at(block, 1UL)->type != AST_PRINT ||
        child_at(block, 2UL)->type != AST_LABEL ||
        child_at(block, 3UL)->type != AST_GOSUB ||
        child_at(block, 4UL)->type != AST_LABEL ||
        child_at(block, 5UL)->type != AST_GOTO ||
        child_at(block, 6UL)->type != AST_LABEL ||
        child_at(block, 7UL)->type != AST_RETURN ||
        child_at(block, 8UL)->type != AST_LABEL ||
        child_at(block, 9UL)->type != AST_END) {
        fail_test("labels and branches", "line labels or branch statements are incorrect");
    }
    ast_destroy(program);
}

static void test_files(void)
{
    static const char source[] =
        "OPEN \"DATA.BIN\" FOR BINARY AS #1\n"
        "PRINT #1, \"FILE\"; VALUE\n"
        "INPUT #1, VALUE\n"
        "LINE INPUT #1, TEXT$\n"
        "GET #1, 1, VALUE\n"
        "PUT #1, 5, VALUE\n"
        "CLOSE #1\n";
    AST_NODE *program;
    AST_NODE *block;

    if (!parse_success("file statements", source, &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (count_children(block) != 7UL ||
        child_at(block, 0UL)->type != AST_OPEN ||
        child_at(block, 0UL)->operation != TOK_BINARY ||
        child_at(block, 1UL)->type != AST_PRINT ||
        (child_at(block, 1UL)->flags & AST_FLAG_FILE) == 0 ||
        child_at(block, 2UL)->type != AST_INPUT ||
        (child_at(block, 2UL)->flags & AST_FLAG_FILE) == 0 ||
        child_at(block, 3UL)->type != AST_LINE_INPUT ||
        child_at(block, 4UL)->type != AST_GET ||
        child_at(block, 5UL)->type != AST_PUT ||
        child_at(block, 6UL)->type != AST_CLOSE) {
        fail_test("file statements", "file I/O AST is incorrect");
    }
    ast_destroy(program);
}

static void test_error_handling_and_data(void)
{
    static const char source[] =
        "ON ERROR GOTO HANDLER\n"
        "DATA 10, -20, \"TEXT\"\n"
        "READ A, B, C$\n"
        "RESTORE 10\n"
        "HANDLER: RESUME NEXT\n";
    AST_NODE *program;
    AST_NODE *block;

    if (!parse_success("error handling and data", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (count_children(block) != 6UL ||
        child_at(block, 0UL)->type != AST_ON_ERROR_GOTO ||
        child_at(block, 1UL)->type != AST_DATA ||
        child_at(block, 2UL)->type != AST_READ ||
        child_at(block, 3UL)->type != AST_RESTORE ||
        child_at(block, 4UL)->type != AST_LABEL ||
        child_at(block, 5UL)->type != AST_RESUME) {
        fail_test("error handling and data", "DATA or error-handling AST is incorrect");
    }
    ast_destroy(program);
}


static void test_restore_without_target(void)
{
    static const char source[] = "RESTORE\n";
    AST_NODE *program;
    AST_NODE *restore_node;

    tests_run++;
    if (!parse_success("RESTORE without target", source,
                       &program, (PARSER *)0)) {
        return;
    }
    restore_node = child_at(program_block(program), 0UL);
    if (restore_node->type != AST_RESTORE ||
        restore_node->text != (const char *)0 ||
        restore_node->text_length != 0UL) {
        fail_test("RESTORE without target",
                  "default RESTORE unexpectedly retained a label");
    }
    ast_destroy(program);
}

static void test_select_case(void)
{
    static const char source[] =
        "SELECT CASE CODE\n"
        "CASE 1, 2\n"
        "  PRINT \"ONE OR TWO\"\n"
        "CASE ELSE\n"
        "  PRINT \"OTHER\"\n"
        "END SELECT\n";
    AST_NODE *program;
    AST_NODE *select_node;

    if (!parse_success("select case", source, &program, (PARSER *)0)) {
        return;
    }
    select_node = child_at(program_block(program), 0UL);
    if (select_node->type != AST_SELECT ||
        count_children(select_node) != 3UL ||
        child_at(select_node, 1UL)->type != AST_CASE ||
        child_at(select_node, 2UL)->type != AST_CASE ||
        (child_at(select_node, 2UL)->flags & 8) == 0) {
        fail_test("select case", "SELECT CASE structure is incorrect");
    }
    ast_destroy(program);
}


static void test_stage17_select_and_option_base(void)
{
    static const char source[] =
        "OPTION BASE 1\n"
        "DIM VALUES(10) AS INTEGER\n"
        "SELECT CASE VALUES(1)\n"
        "CASE 1, 2\n"
        " PRINT 1\n"
        "CASE 3 TO 9\n"
        " PRINT 2\n"
        "CASE IS >= 10\n"
        " PRINT 3\n"
        "CASE ELSE\n"
        " PRINT 0\n"
        "END SELECT\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *select_node;
    AST_NODE *case_node;

    if (!parse_success("stage17 SELECT and OPTION BASE", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (child_at(block, 0UL)->type != AST_OPTION_BASE ||
        child_at(block, 0UL)->number != 1UL) {
        fail_test("stage17 SELECT and OPTION BASE",
                  "OPTION BASE 1 was not parsed");
    }
    select_node = child_at(block, 2UL);
    if (select_node == (AST_NODE *)0 || select_node->type != AST_SELECT) {
        fail_test("stage17 SELECT and OPTION BASE", "SELECT node missing");
    } else {
        case_node = child_at(select_node, 2UL);
        if (case_node == (AST_NODE *)0 ||
            child_at(case_node, 0UL)->type != AST_CASE_RANGE) {
            fail_test("stage17 SELECT and OPTION BASE",
                      "CASE range wrapper missing");
        }
        case_node = child_at(select_node, 3UL);
        if (case_node == (AST_NODE *)0 ||
            child_at(case_node, 0UL)->type != AST_CASE_IS ||
            child_at(case_node, 0UL)->operation != TOK_GREATER_EQUAL) {
            fail_test("stage17 SELECT and OPTION BASE",
                      "CASE IS relational wrapper missing");
        }
    }
    ast_destroy(program);
}

static void test_invalid_option_base_syntax(void)
{
    parse_failure("OPTION BASE rejects values above one",
                  "OPTION BASE 2\n", PARSER_ERROR_EXPECTED_TOKEN);
}

static void test_colon_separated_statements(void)
{
    static const char source[] = "A = 1: B = 2: PRINT A + B\n";
    AST_NODE *program;

    if (!parse_success("colon separated statements", source,
                       &program, (PARSER *)0)) {
        return;
    }
    if (count_children(program_block(program)) != 3UL) {
        fail_test("colon separated statements", "colon did not separate statements");
    }
    ast_destroy(program);
}

static void test_boolean_constants(void)
{
    static const char source[] =
        "IF TRUE AND NOT FALSE THEN\n"
        "  PRINT 1\n"
        "END IF\n";
    AST_NODE *program;
    AST_NODE *if_node;
    AST_NODE *condition;

    if (!parse_success("boolean constants", source,
                       &program, (PARSER *)0)) {
        return;
    }
    if_node = child_at(program_block(program), 0UL);
    condition = child_at(if_node, 0UL);
    if (condition->type != AST_BINARY_EXPRESSION ||
        condition->operation != TOK_AND ||
        child_at(condition, 0UL)->type != AST_BOOLEAN_LITERAL ||
        child_at(condition, 0UL)->number != (unsigned long)(-1L) ||
        child_at(child_at(condition, 1UL), 0UL)->number != 0UL) {
        fail_test("boolean constants", "TRUE/FALSE values or logical AST are incorrect");
    }
    ast_destroy(program);
}

static void test_video_and_nested_blocks(void)
{
    static const char source[] =
        "CLS\n"
        "COLOR 14, 1\n"
        "LOCATE 10, 20\n"
        "IF A THEN\n"
        "  FOR I = 0 TO 2\n"
        "    IF I = 1 THEN PRINT I\n"
        "  NEXT I\n"
        "END IF\n";
    AST_NODE *program;
    AST_NODE *block;

    if (!parse_success("video and nested blocks", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    if (count_children(block) != 4UL ||
        child_at(block, 0UL)->type != AST_CLS ||
        child_at(block, 1UL)->type != AST_COLOR ||
        child_at(block, 2UL)->type != AST_LOCATE ||
        child_at(block, 3UL)->type != AST_IF ||
        child_at(child_at(child_at(block, 3UL), 1UL), 0UL)->type != AST_FOR) {
        fail_test("video and nested blocks", "video or nested block AST is incorrect");
    }
    ast_destroy(program);
}

static void test_eof_builtin_syntax(void)
{
    static const char source[] =
        "IF EOF(1) THEN PRINT \"END\"\n";
    AST_NODE *program;
    AST_NODE *expression;

    if (!parse_success("EOF built-in syntax", source, &program,
                       (PARSER *)0)) {
        return;
    }
    expression = child_at(child_at(program_block(program), 0UL), 0UL);
    if (expression == (AST_NODE *)0 || expression->type != AST_APPLY ||
        expression->text_length != 3UL ||
        memcmp(expression->text, "EOF", 3U) != 0) {
        fail_test("EOF built-in syntax", "EOF call did not produce AST_APPLY");
    }
    ast_destroy(program);
    parse_failure("EOF requires parentheses", "A = EOF\n",
                  PARSER_ERROR_EXPECTED_TOKEN);
}

static void test_bad_syntax(void)
{
    parse_failure("missing THEN", "IF A > 1 PRINT A\n",
                  PARSER_ERROR_EXPECTED_TOKEN);
    parse_failure("missing END IF", "IF A THEN\nPRINT A\n",
                  PARSER_ERROR_MISSING_TERMINATOR);
    parse_failure("missing expression", "A =\n",
                  PARSER_ERROR_UNEXPECTED_TOKEN);
    parse_failure("bad FOR", "FOR I = 1 10\nNEXT I\n",
                  PARSER_ERROR_EXPECTED_TOKEN);
}

static void test_lexer_error_propagation(void)
{
    parse_failure("lexer error propagation", "PRINT @\n",
                  PARSER_ERROR_LEXER);
}


static void test_on_branch_and_randomize_syntax(void)
{
    static const char source[] =
        "ON CHOICE GOTO FIRST, SECOND, 300\n"
        "ON CHOICE GOSUB FIRST, SECOND\n"
        "RANDOMIZE 12345\n"
        "RANDOMIZE\n";
    AST_NODE *program;
    AST_NODE *block;
    AST_NODE *node;

    if (!parse_success("ON branch and RANDOMIZE syntax", source,
                       &program, (PARSER *)0)) {
        return;
    }
    block = program_block(program);
    node = child_at(block, 0UL);
    if (node == (AST_NODE *)0 || node->type != AST_ON_BRANCH ||
        node->operation != TOK_GOTO || count_children(node) != 4UL) {
        fail_test("ON branch and RANDOMIZE syntax",
                  "ON GOTO AST has incorrect selector or targets");
    }
    node = child_at(block, 1UL);
    if (node == (AST_NODE *)0 || node->type != AST_ON_BRANCH ||
        node->operation != TOK_GOSUB || count_children(node) != 3UL) {
        fail_test("ON branch and RANDOMIZE syntax",
                  "ON GOSUB AST has incorrect selector or targets");
    }
    node = child_at(block, 2UL);
    if (node == (AST_NODE *)0 || node->type != AST_RANDOMIZE ||
        count_children(node) != 1UL) {
        fail_test("ON branch and RANDOMIZE syntax",
                  "RANDOMIZE seed was not parsed");
    }
    node = child_at(block, 3UL);
    if (node == (AST_NODE *)0 || node->type != AST_RANDOMIZE ||
        count_children(node) != 0UL) {
        fail_test("ON branch and RANDOMIZE syntax",
                  "RANDOMIZE without seed was not parsed");
    }
    ast_destroy(program);
}

int main(void)
{
    test_empty_program();
    test_assignment_and_precedence();
    test_print_and_input();
    test_if_block_and_inline();
    test_loops();
    test_line_numbered_loop_terminators();
    test_dim_and_global();
    test_sub_function_and_call();
    test_labels_and_branches();
    test_files();
    test_error_handling_and_data();
    test_restore_without_target();
    test_select_case();
    test_stage17_select_and_option_base();
    test_invalid_option_base_syntax();
    test_colon_separated_statements();
    test_boolean_constants();
    test_video_and_nested_blocks();
    test_eof_builtin_syntax();
    test_bad_syntax();
    test_lexer_error_propagation();
    test_on_branch_and_randomize_syntax();

    if (failures != 0) {
        printf("FAIL: %d of %d parser test groups failed.\n",
               failures, tests_run);
        return 1;
    }

    printf("PASS: %d parser test groups completed.\n", tests_run);
    return 0;
}
