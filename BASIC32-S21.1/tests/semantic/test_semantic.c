#include <stdio.h>
#include "lexer.h"
#include "parser.h"
#include "semantic.h"

static int tests_run = 0;
static int failures = 0;

static void fail_test(const char *name, const char *message)
{
    failures++;
    printf("FAIL: %s: %s\n", name, message);
}

static int parse_program(const char *name, const char *source,
                         PARSER *parser, AST_NODE **program)
{
    parser_init(parser, source);
    *program = (AST_NODE *)0;
    if (!parser_parse(parser, program)) {
        printf("  parser error at %lu:%lu: %s (received %s)\n",
               parser->error_line, parser->error_column,
               parser_error_string(parser->error),
               lexer_token_name(parser->received_token));
        fail_test(name, "test source did not parse");
        parser_destroy(parser);
        return 0;
    }
    return 1;
}

static int semantic_success(const char *name, const char *source)
{
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    int result;

    tests_run++;
    if (!parse_program(name, source, &parser, &program)) {
        return 0;
    }
    semantic_init(&semantic);
    result = semantic_analyze(&semantic, program);
    if (!result) {
        printf("  semantic error at %lu:%lu: %s\n",
               semantic.error_line, semantic.error_column,
               semantic_error_string(semantic.error));
        fail_test(name, "valid program was rejected");
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
    parser_destroy(&parser);
    return result;
}

static int semantic_failure(const char *name, const char *source,
                            SEMANTIC_ERROR expected)
{
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    int result;
    SEMANTIC_ERROR actual;

    tests_run++;
    if (!parse_program(name, source, &parser, &program)) {
        return 0;
    }
    semantic_init(&semantic);
    result = semantic_analyze(&semantic, program);
    actual = semantic.error;
    if (result) {
        fail_test(name, "invalid program was accepted");
    } else if (actual != expected) {
        printf("  expected %s, received %s at %lu:%lu\n",
               semantic_error_string(expected),
               semantic_error_string(actual),
               semantic.error_line, semantic.error_column);
        fail_test(name, "unexpected semantic error");
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
    parser_destroy(&parser);
    return !result && actual == expected;
}

static void test_stage21_double_type_semantics(void)
{
    semantic_success("explicit DOUBLE scalar and array",
        "DIM R AS DOUBLE\n"
        "DIM VALUES(3) AS DOUBLE\n"
        "R = 10\n"
        "VALUES(1) = 2.5\n");
    semantic_success("mixed INTEGER and DOUBLE arithmetic",
        "DIM R AS DOUBLE\n"
        "R = 10 + 2.5\n"
        "R = 7 / 2.0\n"
        "IF R > 3 THEN PRINT R\n");
    semantic_success("INTEGER promotion in DOUBLE function argument",
        "FUNCTION F(VALUE AS DOUBLE) AS DOUBLE\n"
        "F = VALUE + 0.5\n"
        "END FUNCTION\n"
        "DIM R AS DOUBLE\n"
        "R = F(2)\n");
    semantic_success("DOUBLE array parameter",
        "DIM VALUES(2) AS DOUBLE\n"
        "SUB SHOW(ITEMS() AS DOUBLE)\n"
        "PRINT ITEMS(1)\n"
        "END SUB\n"
        "CALL SHOW(VALUES)\n");
    semantic_failure("cannot assign DOUBLE to INTEGER",
        "DIM R AS INTEGER\nR = 2.5\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
}

static void test_implicit_types(void)
{
    static const char source[] =
        "IDADE = 21\n"
        "NOME$ = \"ANA\"\n"
        "IDADE = IDADE + 1\n"
        "NOME$ = NOME$ + \" SILVA\"\n";
    PARSER parser;
    AST_NODE *program;
    SEMANTIC semantic;
    SEMANTIC_TYPE type;
    int is_array;

    tests_run++;
    if (!parse_program("implicit types", source, &parser, &program)) {
        return;
    }
    semantic_init(&semantic);
    if (!semantic_analyze(&semantic, program)) {
        printf("  semantic error: %s\n", semantic_error_string(semantic.error));
        fail_test("implicit types", "valid program was rejected");
    } else {
        if (!semantic_lookup_global(&semantic, "IDADE", 5UL,
                                    &type, &is_array) ||
            type != SEM_TYPE_INTEGER || is_array) {
            fail_test("implicit types", "IDADE was not inferred as scalar INTEGER");
        }
        if (!semantic_lookup_global(&semantic, "NOME$", 5UL,
                                    &type, &is_array) ||
            type != SEM_TYPE_STRING || is_array) {
            fail_test("implicit types", "NOME$ was not inferred as scalar STRING");
        }
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
    parser_destroy(&parser);
}

static void test_dim_and_arrays(void)
{
    static const char source[] =
        "DIM VALORES(10) AS INTEGER\n"
        "DIM NOMES$(5)\n"
        "VALORES(0) = 100\n"
        "NOMES$(1) = \"ANA\"\n"
        "PRINT VALORES(0)\n";
    semantic_success("DIM and arrays", source);
}

static void test_sub_function_calls(void)
{
    static const char source[] =
        "FUNCTION SOMA(A, B) AS INTEGER\n"
        "  SOMA = A + B\n"
        "END FUNCTION\n"
        "SUB MOSTRA(NOME$)\n"
        "  PRINT NOME$\n"
        "END SUB\n"
        "X = SOMA(2, 3)\n"
        "CALL MOSTRA(\"ANA\")\n";
    semantic_success("SUB and FUNCTION calls", source);
}

static void test_recursive_function(void)
{
    static const char source[] =
        "FUNCTION FAT(N)\n"
        "  IF N <= 1 THEN\n"
        "    FAT = 1\n"
        "  ELSE\n"
        "    FAT = N * FAT(N - 1)\n"
        "  END IF\n"
        "END FUNCTION\n"
        "X = FAT(5)\n";
    semantic_success("recursive function", source);
}

static void test_array_parameter_by_reference(void)
{
    static const char source[] =
        "DIM V(9)\n"
        "SUB ZERA(A())\n"
        "  A(0) = 0\n"
        "END SUB\n"
        "CALL ZERA(V)\n";
    semantic_success("array parameter by reference", source);
}

static void test_global_alias(void)
{
    static const char source[] =
        "TOTAL = 7\n"
        "SUB MOSTRA\n"
        "  GLOBAL TOTAL\n"
        "  TOTAL = TOTAL + 1\n"
        "  PRINT TOTAL\n"
        "END SUB\n"
        "CALL MOSTRA\n";
    semantic_success("GLOBAL alias", source);
}

static void test_global_created_by_declaration(void)
{
    static const char source[] =
        "SUB INCREMENTA\n"
        "  GLOBAL CONTADOR\n"
        "  CONTADOR = CONTADOR + 1\n"
        "END SUB\n"
        "CALL INCREMENTA\n";
    semantic_success("GLOBAL creates global symbol", source);
}

static void test_loop_and_exit(void)
{
    static const char source[] =
        "FOR I = 0 TO 10\n"
        "  IF I = 5 THEN EXIT FOR\n"
        "NEXT I\n"
        "WHILE I < 20\n"
        "  EXIT WHILE\n"
        "WEND\n"
        "DO\n"
        "  EXIT DO\n"
        "LOOP\n";
    semantic_success("loops and EXIT", source);
}

static void test_labels(void)
{
    static const char source[] =
        "GOTO INICIO\n"
        "INICIO: PRINT \"OK\"\n"
        "GOSUB 100\n"
        "END\n"
        "100: RETURN\n";
    semantic_success("symbolic and numeric labels", source);
}

static void test_string_concatenation_and_comparison(void)
{
    static const char source[] =
        "A$ = \"ABC\" + \"DEF\"\n"
        "IF A$ <> \"XYZ\" THEN PRINT A$\n";
    semantic_success("string concatenation and comparison", source);
}

static void test_select_case(void)
{
    static const char source[] =
        "A = 2\n"
        "SELECT CASE A\n"
        "CASE 1\n"
        "  PRINT 1\n"
        "CASE 2, 3\n"
        "  PRINT 2\n"
        "CASE ELSE\n"
        "  PRINT 0\n"
        "END SELECT\n";
    semantic_success("SELECT CASE", source);
}


static void test_explicit_string_types(void)
{
    static const char source[] =
        "DIM MENSAGEM AS STRING\n"
        "MENSAGEM = \"OLA\"\n"
        "FUNCTION SAUDACAO(NOME$) AS STRING\n"
        "  GLOBAL MENSAGEM\n"
        "  SAUDACAO = MENSAGEM + NOME$\n"
        "END FUNCTION\n"
        "RESULTADO$ = SAUDACAO(\"ANA\")\n";
    semantic_success("explicit AS STRING types", source);
}

static void test_global_array_alias(void)
{
    static const char source[] =
        "DIM ITENS(2) AS INTEGER\n"
        "SUB ALTERA\n"
        "  GLOBAL ITENS\n"
        "  ITENS(0) = 123\n"
        "END SUB\n"
        "CALL ALTERA\n";
    semantic_success("GLOBAL array alias", source);
}

static void test_local_shadowing(void)
{
    static const char source[] =
        "TOTAL = 100\n"
        "SUB USA_LOCAL\n"
        "  TOTAL = 5\n"
        "  PRINT TOTAL\n"
        "END SUB\n"
        "CALL USA_LOCAL\n"
        "PRINT TOTAL\n";
    semantic_success("local variables shadow globals", source);
}

static void run_error_tests(void)
{
    semantic_failure("mixed addition types",
        "A$ = \"TEXT\" + 2\n", SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("assignment type mismatch",
        "A = \"TEXT\"\n", SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("LINE INPUT requires string",
        "LINE INPUT A\n", SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("string IF condition",
        "A$ = \"X\"\nIF A$ THEN PRINT 1\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("wrong argument count",
        "SUB S(A)\nEND SUB\nCALL S()\n",
        SEMANTIC_ERROR_ARGUMENT_COUNT);
    semantic_failure("wrong argument type",
        "SUB S(A)\nEND SUB\nCALL S(\"X\")\n",
        SEMANTIC_ERROR_ARGUMENT_TYPE);
    semantic_failure("array argument requires array",
        "SUB S(A())\nEND SUB\nX = 1\nCALL S(X)\n",
        SEMANTIC_ERROR_ARGUMENT_TYPE);
    semantic_failure("undeclared array",
        "PRINT A(1)\n", SEMANTIC_ERROR_UNDECLARED_ARRAY);
    semantic_failure("array index must be integer",
        "DIM A(10)\nX$ = \"X\"\nPRINT A(X$)\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("EXIT outside loop",
        "EXIT FOR\n", SEMANTIC_ERROR_INVALID_EXIT);
    semantic_failure("undefined label",
        "GOTO INEXISTENTE\n", SEMANTIC_ERROR_UNDEFINED_LABEL);
    semantic_failure("duplicate label",
        "INICIO: PRINT 1\nINICIO: PRINT 2\n",
        SEMANTIC_ERROR_DUPLICATE_LABEL);
    semantic_failure("invalid file channel",
        "OPEN \"ARQ.TXT\" FOR INPUT AS #17\n",
        SEMANTIC_ERROR_INVALID_FILE_CHANNEL);
    semantic_failure("OPEN filename must be string",
        "OPEN 123 FOR INPUT AS #1\n", SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("positive integer overflow literal",
        "A = 2147483648\n",
        SEMANTIC_ERROR_INVALID_INTEGER_LITERAL);
    semantic_failure("duplicate DIM",
        "DIM A(10)\nDIM A(20)\n",
        SEMANTIC_ERROR_DUPLICATE_SYMBOL);
    semantic_failure("duplicate SUB/FUNCTION name",
        "SUB X\nEND SUB\nFUNCTION X()\nX = 1\nEND FUNCTION\n",
        SEMANTIC_ERROR_DUPLICATE_SYMBOL);
    semantic_failure("function used as SUB",
        "FUNCTION F()\nF = 1\nEND FUNCTION\nCALL F\n",
        SEMANTIC_ERROR_WRONG_SUBPROGRAM_KIND);
    semantic_failure("GLOBAL outside subprogram",
        "GLOBAL TOTAL\n", SEMANTIC_ERROR_INVALID_GLOBAL);
    semantic_failure("array used as scalar",
        "DIM A(5)\nX = A\n", SEMANTIC_ERROR_NOT_ARRAY);
}

static void test_video_statements_and_dimension_functions(void)
{
    static const char source[] =
        "CLS\n"
        "LOCATE 2, 3\n"
        "COLOR 15, 0\n"
        "W = SCREENWIDTH()\n"
        "H = SCREENHEIGHT()\n";
    semantic_success("video statements and dimension functions", source);
}

static void test_screen_dimension_wrong_arguments(void)
{
    semantic_failure("screen dimension function arguments",
        "W = SCREENWIDTH(1)\n", SEMANTIC_ERROR_ARGUMENT_COUNT);
}

static void test_color_requires_integers(void)
{
    semantic_failure("COLOR requires integers",
        "COLOR 1, \"BLACK\"\n", SEMANTIC_ERROR_TYPE_MISMATCH);
}

static void test_signed_integer_boundary(void)
{
    static const char source[] = "A = -2147483648\n";
    semantic_success("minimum signed 32-bit integer", source);
}

static void test_error_builtin_variables(void)
{
    static const char source[] =
        "PRINT ERR\n"
        "PRINT ERR$\n";
    semantic_success("ERR and ERR$ built-ins", source);
}

static void test_error_builtin_variables_are_read_only(void)
{
    semantic_failure("ERR is read-only", "ERR = 10\n",
                     SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("ERR$ is read-only", "ERR$ = \"TEXT\"\n",
                     SEMANTIC_ERROR_READ_ONLY_BUILTIN);
}

static void test_intrinsic_function_types(void)
{
    static const char source[] =
        "A = LEN(\"BASIC\")\n"
        "B$ = LEFT$(\"BASIC\", 2)\n"
        "C$ = RIGHT$(\"BASIC\", 2)\n"
        "D$ = MID$(\"BASIC\", 2, 3)\n"
        "E = INSTR(\"BASIC\", \"AS\")\n"
        "F = INSTR(2, \"BASIC\", \"AS\")\n"
        "G$ = CHR$(65)\n"
        "H = ASC(\"A\")\n"
        "I$ = STR$(123)\n"
        "J = VAL(\"-12\")\n"
        "K$ = SPACE$(3)\n"
        "L$ = STRING$(4, \"x\")\n"
        "M = ABS(-2) + SGN(3) + MIN(2, 3) + MAX(4, 5) + SQR(16) + RND()\n"
        "N = GCD(48, 18) + LCM(4, 6) + CLAMP(10, 1, 8)\n"
        "P = ISODD(3) + ISEVEN(4)\n"
        "H$ = HEX$(255) + OCT$(8) + BIN$(5)\n"
        "Q = HEXVAL(\"FF\") + OCTVAL(\"10\") + BINVAL(\"11\")\n";
    semantic_success("intrinsic function types", source);
}

static void test_intrinsic_argument_type_errors(void)
{
    semantic_failure("LEN requires STRING", "A = LEN(10)\n",
                     SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("ABS requires INTEGER", "A = ABS(\"X\")\n",
                     SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("STRING second argument type",
                     "A$ = STRING$(3, 1 + \"X\")\n",
                     SEMANTIC_ERROR_TYPE_MISMATCH);
}

static void test_intrinsic_argument_count_errors(void)
{
    semantic_failure("LEFT$ argument count", "A$ = LEFT$(\"ABC\")\n",
                     SEMANTIC_ERROR_ARGUMENT_COUNT);
    semantic_failure("RND argument count", "A = RND(1, 2)\n",
                     SEMANTIC_ERROR_ARGUMENT_COUNT);
}

static void test_intrinsic_names_are_reserved_for_functions(void)
{
    semantic_failure("intrinsic name reserved",
        "FUNCTION LEN(X$)\n"
        "LEN = 1\n"
        "END FUNCTION\n", SEMANTIC_ERROR_DUPLICATE_SYMBOL);
}


static void test_data_integer_boundaries(void)
{
    semantic_success("DATA minimum INTEGER", "DATA -2147483648\n");
    semantic_failure("DATA positive INTEGER overflow",
                     "DATA 2147483648\n",
                     SEMANTIC_ERROR_INVALID_INTEGER_LITERAL);
}


static void test_stage16_clock_and_branch_semantics(void)
{
    semantic_success("ON branches and RANDOMIZE",
        "CHOICE = 2\n"
        "ON CHOICE GOTO FIRST, SECOND\n"
        "ON CHOICE GOSUB FIRST, SECOND\n"
        "RANDOMIZE 42\n"
        "RANDOMIZE\n"
        "FIRST:\nRETURN\n"
        "SECOND:\nRETURN\n");
    semantic_success("clock built-in types",
        "SECONDS = TIMER\n"
        "DATE_TEXT$ = DATE$\n"
        "TIME_TEXT$ = TIME$()\n");
    semantic_failure("ON selector must be INTEGER",
        "ON \"BAD\" GOTO TARGET\nTARGET:\nEND\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("RANDOMIZE seed must be INTEGER",
        "RANDOMIZE \"BAD\"\n", SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("DATE$ is read-only",
        "DATE$ = \"12-28-2026\"\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("TIMER is read-only",
        "TIMER = 10\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("DIM cannot shadow clock intrinsic",
        "DIM TIMER AS INTEGER\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("DIM cannot shadow string intrinsic",
        "DIM DATE$ AS STRING\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("GLOBAL cannot alias clock intrinsic",
        "SUB TEST\nGLOBAL TIMER\nEND SUB\n",
        SEMANTIC_ERROR_READ_ONLY_BUILTIN);
}


static void test_stage17_select_option_base_and_intrinsics(void)
{
    semantic_success("SELECT CASE ranges and IS comparisons",
        "A = 7\n"
        "SELECT CASE A\n"
        "CASE 1 TO 5\nPRINT 1\n"
        "CASE IS >= 6, 0\nPRINT 2\n"
        "CASE ELSE\nPRINT 3\n"
        "END SELECT\n");
    semantic_success("OPTION BASE one before arrays",
        "OPTION BASE 1\nDIM A(10) AS INTEGER\nA(1) = 1\n");
    semantic_success("OPTION BASE zero explicit",
        "OPTION BASE 0\nDIM A(10) AS INTEGER\nA(0) = 1\n");
    semantic_failure("OPTION BASE after array declaration",
        "DIM A(10) AS INTEGER\nOPTION BASE 1\n",
        SEMANTIC_ERROR_INVALID_OPERATION);
    semantic_failure("duplicate OPTION BASE",
        "OPTION BASE 0\nOPTION BASE 1\n",
        SEMANTIC_ERROR_INVALID_OPERATION);
    semantic_failure("OPTION BASE inside IF",
        "IF 1 THEN\nOPTION BASE 1\nEND IF\n",
        SEMANTIC_ERROR_INVALID_OPERATION);
    semantic_failure("SELECT CASE range type mismatch",
        "A = 1\nSELECT CASE A\nCASE 1 TO \"X\"\nEND SELECT\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_failure("SELECT CASE IS type mismatch",
        "A = 1\nSELECT CASE A\nCASE IS > \"X\"\nEND SELECT\n",
        SEMANTIC_ERROR_TYPE_MISMATCH);
    semantic_success("additional string intrinsic types",
        "A$ = UCASE$(\"mixed\")\n"
        "B$ = LCASE$(\"MIXED\")\n"
        "C$ = LTRIM$(\"  x\")\n"
        "D$ = RTRIM$(\"x  \")\n"
        "E$ = TRIM$(\" x \")\n"
        "F$ = REVERSE$(\"abc\")\n"
        "G$ = INKEY$\n");
    semantic_failure("INKEY$ requires no arguments",
        "A$ = INKEY$(1)\n", SEMANTIC_ERROR_ARGUMENT_COUNT);
    semantic_failure("INKEY$ is reserved read-only intrinsic",
        "DIM INKEY$ AS STRING\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("UCASE$ cannot be assigned",
        "UCASE$ = \"TEXT\"\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
    semantic_failure("UCASE$ cannot be read as a variable",
        "A$ = UCASE$\n", SEMANTIC_ERROR_READ_ONLY_BUILTIN);
}

int main(void)
{
    test_implicit_types();
    test_stage21_double_type_semantics();
    test_dim_and_arrays();
    test_sub_function_calls();
    test_recursive_function();
    test_array_parameter_by_reference();
    test_global_alias();
    test_global_created_by_declaration();
    test_loop_and_exit();
    test_labels();
    test_string_concatenation_and_comparison();
    test_select_case();
    test_explicit_string_types();
    test_global_array_alias();
    test_local_shadowing();
    test_signed_integer_boundary();
    test_error_builtin_variables();
    test_error_builtin_variables_are_read_only();
    test_intrinsic_function_types();
    test_intrinsic_argument_type_errors();
    test_intrinsic_argument_count_errors();
    test_intrinsic_names_are_reserved_for_functions();
    test_data_integer_boundaries();
    test_video_statements_and_dimension_functions();
    test_screen_dimension_wrong_arguments();
    test_color_requires_integers();
    run_error_tests();
    test_stage16_clock_and_branch_semantics();
    test_stage17_select_option_base_and_intrinsics();

    if (failures != 0) {
        printf("FAIL: %d of %d semantic test groups failed.\n",
               failures, tests_run);
        return 1;
    }
    printf("PASS: %d semantic test groups completed.\n", tests_run);
    return 0;
}
