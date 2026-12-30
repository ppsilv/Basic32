# BASIC-32 — Parser e AST (etapa 2)


> **Nota de status (Stage 20):** este documento registra a implementação e as
> limitações observadas na etapa 2. A seção 5 é histórica e não descreve o
> parser atual. Para a gramática vigente, consulte `SPEC-GRAMMAR.md`; para
> validação de tipos/escopos, `SPEC-SEMANTIC.md`; e para execução, `SPEC-VM.md`.


Status: **implementado e testado como etapa independente**. Esta entrega é o primeiro parser funcional, não ainda o parser completo de todos os recursos previstos para BASIC-32 1.0.

## 1. Objetivo e limites

O parser recebe o mesmo buffer-fonte usado pelo lexer, consome os tokens do lexer real e produz uma árvore sintática abstrata (AST). Ele não abre arquivos, não escreve no console e não acessa vídeo, teclado ou APIs do sistema operacional.

A implementação usa:

- parser descendente recursivo para instruções e blocos;
- níveis recursivos de precedência para expressões;
- AST com nós ligados por listas de filhos;
- alocação exclusivamente pela interface `b32_memory_alloc()` / `b32_memory_free()`;
- erros com linha, coluna, token recebido e, quando aplicável, token esperado.

O parser falha na primeira ocorrência sintática ou léxica. Recuperação de erros e relatório de múltiplos erros ficam para uma etapa posterior.

## 2. Interface pública

Arquivos:

- `src/compiler/parser.h`
- `src/compiler/parser.c`

Dependência de memória:

- `src/platform/memory/memory.h`
- `src/platform/memory/memory_stdlib.c`

Uso típico:

```c
PARSER parser;
AST_NODE *program;

parser_init(&parser, source_text);
program = (AST_NODE *)0;
if (parser_parse(&parser, &program)) {
    /* analisar ou percorrer a AST */
    ast_destroy(program);
} else {
    /* consultar parser.error, parser.error_line e parser.error_column */
}
parser_destroy(&parser);
```

`parser_parse()` devolve 1 em sucesso e 0 em erro. A AST pertence ao chamador e deve ser liberada com `ast_destroy()`. `parser_destroy()` encerra o estado do parser/lexer, mas não libera a AST retornada.

### Vida útil do fonte

Os campos `AST_NODE.text` apontam para fatias não proprietárias do buffer original. Portanto, o buffer-fonte precisa permanecer válido enquanto qualquer parte da AST que use esses campos estiver em uso.

## 3. Forma geral da AST

Todo nó tem:

- `type`: categoria do nó;
- `operation`: operador, modo ou token contextual associado;
- `text` e `text_length`: nome ou fatia do texto de origem, quando aplicável;
- `number`: literal, número de linha, canal ou contagem, conforme o tipo do nó;
- `line` e `column`: posição inicial;
- `flags`: atributos auxiliares;
- `first_child` e `last_child`: lista de filhos;
- `next`: próximo irmão na lista do pai.

O nó `AST_PROGRAM` tem um filho `AST_BLOCK`. Cada `AST_BLOCK` contém a sequência de instruções em ordem de origem.

### Ordem dos filhos por nó

| Nó | Filhos em ordem |
|---|---|
| `AST_ASSIGN` | destino, expressão |
| `AST_BINARY_EXPRESSION` | operando esquerdo, operando direito |
| `AST_UNARY_EXPRESSION` | operando |
| `AST_APPLY` | argumentos ou índice(s) sintáticos; a análise semântica decidirá chamada versus array |
| `AST_PRINT` | nós `AST_PRINT_ITEM` |
| `AST_PRINT_ITEM` | expressão; `flags` informa o separador posterior |
| `AST_INPUT`, `AST_LINE_INPUT` | destinos de entrada |
| `AST_DIM` | nós `AST_DIM_ITEM` |
| `AST_DIM_ITEM` | expressão do limite superior, se for array |
| `AST_IF` | condição, bloco THEN, bloco ELSE opcional |
| `AST_FOR` | início, fim, STEP opcional, bloco; `AST_FLAG_HAS_STEP` informa a presença do STEP |
| `AST_WHILE` | condição, bloco |
| `AST_DO` | bloco, condição opcional; `operation` é `TOK_WHILE` ou `TOK_UNTIL` |
| `AST_LOCATE` | linha, coluna |
| `AST_OPEN` | expressão do nome do arquivo |
| `AST_GET`, `AST_PUT` | posição, valor/destino |
| `AST_DATA`, `AST_READ` | lista de valores ou destinos |
| `AST_SUB_DECLARATION`, `AST_FUNCTION_DECLARATION` | parâmetros, seguidos pelo bloco; `number` contém a quantidade de parâmetros |
| `AST_SELECT` | expressão seletora, seguida de nós `AST_CASE` |
| `AST_ON_BRANCH` | expressão seletora, seguida de nós `AST_BRANCH_TARGET`; `operation` é `TOK_GOTO` ou `TOK_GOSUB` |
| `AST_RANDOMIZE` | expressão-semente opcional |
| `AST_CASE` | expressões do caso, seguidas pelo bloco; `AST_FLAG_CASE_ELSE` marca CASE ELSE |

### Flags públicas

- `AST_FLAG_ARRAY`: parâmetro ou declaração de array.
- `AST_FLAG_FILE`: instrução de I/O usa canal de arquivo.
- `AST_FLAG_PROMPT`: entrada possui prompt; `text` contém o literal bruto.
- `AST_FLAG_CASE_ELSE`: nó representa `CASE ELSE`.
- `AST_FLAG_HAS_STEP`: laço FOR possui STEP explícito.
- `AST_FLAG_NEGATIVE`: literal negativo de DATA.
- `AST_SEPARATOR_NONE`, `AST_SEPARATOR_COMMA`, `AST_SEPARATOR_SEMICOLON`: separador após item de PRINT.

Para nós `AST_OPEN`, `operation` indica `TOK_INPUT`, `TOK_OUTPUT`, `TOK_APPEND` ou `TOK_BINARY`; `number` é o canal. Para nós de branch (`GOTO`, `GOSUB`, `RESTORE`, `ON ERROR GOTO`), `operation` distingue rótulo simbólico de destino numérico.

Os booleanos `TRUE` e `FALSE` são representados por `AST_BOOLEAN_LITERAL`: `number` é `(unsigned long)(-1L)` para TRUE e `0UL` para FALSE, de acordo com a semântica BASIC definida.

## 4. Sintaxe já reconhecida

### Linhas, rótulos e instruções

- Linhas numeradas: `10 PRINT 1`.
- Linhas numeradas com dois-pontos: `100: RETURN`.
- Rótulos simbólicos: `FINAL: END`.
- Instruções separadas por `:`.
- Linhas vazias e comentários `REM`/apóstrofo, conforme os tokens do lexer.

### Instruções simples

- atribuição com ou sem `LET`;
- `PRINT`, `PRINT #canal, ...`;
- `INPUT`, `INPUT #canal, ...`;
- `LINE INPUT`, `LINE INPUT #canal, ...`;
- `DIM`, `GLOBAL`;
- `CALL`, `GOTO`, `GOSUB`, `RETURN`, `STOP`, `END`;
- `CLS`, `LOCATE`;
- `OPEN`, `CLOSE`, `GET`, `PUT`;
- `ON ERROR GOTO`, `RESUME`, `DATA`, `READ`, `RESTORE`.

### Blocos

- `IF ... THEN ... [ELSE ...] END IF`;
- IF de uma linha com ELSE opcional;
- `FOR ... TO ... [STEP ...] ... NEXT [variável]`;
- `WHILE ... WEND`;
- `DO ... LOOP [WHILE expressão | UNTIL expressão]`;
- `SUB ... END SUB`;
- `FUNCTION ... [AS INTEGER | AS STRING] ... END FUNCTION`;
- `SELECT CASE`, com expressões separadas por vírgula e `CASE ELSE`.

### Expressões

- literais inteiros, strings, `TRUE` e `FALSE`;
- identificadores, chamadas/acessos com parênteses;
- agrupamento com parênteses;
- unários `+`, `-`, `NOT`;
- `^`, `*`, `/`, `MOD`, `+`, `-`;
- relacionais `=`, `<>`, `<`, `>`, `<=`, `>=`;
- `AND`, `XOR`, `OR`.

A precedência implementada respeita o rascunho `SPEC-GRAMMAR.md`: potência é associativa à direita e tem precedência maior que o sinal unário; `NOT` precede `AND`; depois vêm `XOR` e `OR`.

## 5. Pontos ainda não implementados ou não congelados

O parser desta etapa ainda não cobre integralmente a gramática planejada. Em particular:

- `SELECT CASE IS ...`, intervalos e comparadores de faixa;
- `ELSEIF` como palavra-chave própria (pode ser escrito com IF aninhado no ELSE);
- `DIM` com limites inferior/superior explícitos; a forma atual usa limite superior e índice mínimo 0;
- `CASE` com intervalos;
- recuperação sintática para continuar após um erro;
- resolução semântica de nome para distinguir função de array em `IDENTIFIER(...)`;
- verificação de tipos, escopos, parâmetros, nomes duplicados e destinos de GOTO;
- validação de regras contextuais, como `EXIT` dentro do laço apropriado;
- semântica de execução e geração de bytecode.

A análise semântica será responsável por validar detalhes que dependem de símbolos, como se `A(2)` é chamada de função ou acesso a array.

## 6. Erros

Categorias públicas em `PARSER_ERROR`:

- `PARSER_ERROR_LEXER`;
- `PARSER_ERROR_UNEXPECTED_TOKEN`;
- `PARSER_ERROR_EXPECTED_TOKEN`;
- `PARSER_ERROR_INVALID_STATEMENT`;
- `PARSER_ERROR_MISSING_TERMINATOR`;
- `PARSER_ERROR_OUT_OF_MEMORY`.

O parser informa posição de linha e coluna e disponibiliza token esperado/recebido quando aplicável. O erro léxico original permanece acessível na estrutura `lexer` contida no parser.

## 7. Testes isolados

```sh
make test-parser
```

Executa os testes do parser com o lexer real e a implementação padrão do serviço de memória.

```sh
make test
```

Executa primeiro os testes isolados do lexer e depois os do parser.


## 8. Recursos da etapa 16

O parser reconhece `ON expressão GOTO/GOSUB destino1, destino2, ...` como
`AST_ON_BRANCH`, e `RANDOMIZE` com expressão-semente opcional como
`AST_RANDOMIZE`. Os nomes de intrínsecas `DATE$`, `TIME$` e `TIMER` mantêm a
representação normal de identificador/aplicação; a análise semântica resolve
seu tipo e a geração as encaminha ao runtime de relógio.


## Errata 0.20.1 — linhas numeradas antes de terminadores

Em blocos estruturados, uma linha como `170 NEXT X` contém um rótulo numérico
e o terminador do `FOR`. O parser deve registrar o rótulo e encerrar a sequência
do corpo sem tentar interpretar `NEXT` como uma instrução independente. A
mesma regra vale para os demais terminadores reconhecidos pelo conjunto de
parada do bloco. A regressão é coberta por `test_line_numbered_loop_terminators`
e pelos testes de conformidade `line_numbered_loops` e `mandel`.
