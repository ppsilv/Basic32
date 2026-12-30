# BASIC-32 — análise semântica (etapa 3)

> **Nota de status (Stage 20):** este documento começou como snapshot da
> análise semântica da etapa 3 e recebeu adendos posteriores. A seção 10
> descreve limitações daquela etapa (por exemplo, ausência de codegen) e não
> o estado geral do compilador atual. Consulte `SPEC-STATUS.md` para o resumo
> vigente e `SPEC-GRAMMAR.md` para a sintaxe atual.


Status: **primeira implementação funcional, testada de forma independente**.

Este documento iniciou como snapshot da análise semântica da etapa 3. O estado atual, após Stage 21, inclui geração de bytecode no pipeline do compilador e os tipos INTEGER, DOUBLE e STRING; consulte `SPEC-STATUS.md` e `SPEC-FLOATING-POINT.md` para as regras normativas vigentes. As seções históricas abaixo devem ser lidas considerando esses adendos.

## 1. Arquivos e dependências

- `src/compiler/semantic.h`
- `src/compiler/semantic.c`
- `tests/semantic/test_semantic.c`

O analisador depende somente das estruturas de AST (`parser.h`) e da interface de memória (`memory.h`). Não acessa filesystem, console, vídeo, teclado, relógio ou APIs do sistema operacional.

## 2. Uso da API

```c
PARSER parser;
AST_NODE *program;
SEMANTIC semantic;

parser_init(&parser, source_text);
program = (AST_NODE *)0;

if (parser_parse(&parser, &program)) {
    semantic_init(&semantic);
    if (semantic_analyze(&semantic, program)) {
        /* AST validada semanticamente */
    } else {
        /* consultar semantic.error, error_line e error_column */
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
}
parser_destroy(&parser);
```

A AST e o buffer-fonte precisam continuar válidos durante a análise. O analisador não assume a propriedade da AST. `semantic_destroy()` libera a tabela de símbolos, descritores de parâmetros, rótulos e escopos internos.

## 3. Tipos

Tipos escalares implementados no Stage 21:

- `INTEGER`: inteiro com sinal de 32 bits;
- `DOUBLE`: ponto flutuante baseado no tipo `double` de C;
- `STRING`: string dinâmica.

Arrays mantêm um tipo de elemento `INTEGER`, `DOUBLE` ou `STRING`. DOUBLE deve ser declarado explicitamente com `AS DOUBLE`.

### Inferência por nome

- identificador sem `$`: `INTEGER` implícito;
- identificador terminado em `$`: `STRING` implícito.
- `DIM nome AS INTEGER`, `DIM nome AS DOUBLE` e `DIM nome AS STRING` podem declarar explicitamente o tipo; nesse caso, `AS` define o tipo do símbolo.
- O tipo de uma variável é fixo dentro do seu escopo.
- Variáveis implícitas são criadas no primeiro uso. Valores iniciais (zero ou string vazia) serão responsabilidade do runtime/VM.

Exemplos:

```basic
IDADE = 32
NOME$ = "ANA"
DIM MENSAGEM AS STRING
MENSAGEM = "OLA"
DIM VALORES(100) AS INTEGER
DIM NOMES$(20)
```

O limite de `DIM nome(N)` é inclusivo; a faixa definida pela linguagem é `0..N`. A análise semântica verifica que a expressão de limite seja INTEGER. A validação de limite negativo, alocação, overflow de tamanho e acesso fora dos limites será feita no runtime/VM.

## 4. Escopos

- O bloco principal possui o escopo global.
- Cada `SUB` e `FUNCTION` possui um escopo local independente.
- Parâmetros são símbolos locais do subprograma.
- Variáveis locais não acessam variáveis globais implicitamente.
- `GLOBAL nome` dentro de um subprograma cria uma referência explícita ao símbolo global. Caso ele ainda não exista, é criado como variável global implícita, com tipo inferido pelo nome.
- Uma declaração `GLOBAL` não pode ser usada no bloco principal nem depois que o mesmo nome já foi criado como variável/ parâmetro local no subprograma.
- SUB/FUNCTION são registrados antes da análise dos corpos, permitindo chamadas antecipadas e recursão.

## 5. SUB e FUNCTION

- `CALL` deve chamar um `SUB`.
- Uma expressão `nome(...)` deve resolver para uma `FUNCTION` ou para um array declarado.
- Quantidade e tipos dos parâmetros são verificados.
- Parâmetros escalares INTEGER, DOUBLE e STRING são verificados por tipo; INTEGER pode ser promovido para um parâmetro DOUBLE.
- Parâmetros declarados como `nome()` exigem um array real do mesmo tipo do parâmetro (INTEGER, DOUBLE ou STRING). O array é passado por referência no modelo da linguagem.
- O tipo de retorno de FUNCTION é definido por `AS INTEGER`, `AS DOUBLE` ou `AS STRING`, quando presente; caso contrário, pelo sufixo `$` do nome.
- O nome da função é disponibilizado como variável local de retorno.
- Esta etapa não exige que todos os caminhos de execução atribuam explicitamente a variável de retorno; sua inicialização padrão será definida pelo runtime.

## 6. Expressões e operadores

- Literais numéricos e variáveis INTEGER produzem INTEGER.
- Strings e variáveis STRING produzem STRING.
- `+` aceita STRING + STRING ou operandos numéricos INTEGER/DOUBLE.
- `-`, `*`, `/` e `^` aceitam operandos numéricos; o resultado é DOUBLE quando ao menos um operando é DOUBLE.
- `MOD`, `AND`, `OR`, `XOR` e `NOT` continuam exigindo INTEGER. Unary `+` e unary `-` aceitam INTEGER ou DOUBLE e preservam o tipo.
- Comparações aceitam pares de operandos numéricos mistos ou duas STRING e produzem INTEGER.
- Condições de `IF`, `WHILE`, `DO ... LOOP WHILE/UNTIL` exigem INTEGER; zero é falso e diferente de zero é verdadeiro.
- `TRUE` e `FALSE` são INTEGER, respectivamente -1 e 0.
- INTEGER é promovido automaticamente para DOUBLE em atribuições, argumentos de parâmetro DOUBLE, operações mistas, arrays DOUBLE, destinos INPUT/READ DOUBLE. Não há conversão automática DOUBLE para INTEGER nem conversão número/STRING.
- O literal positivo máximo é 2147483647. O valor 2147483648 só é aceito diretamente sob unary minus, formando -2147483648.
- Overflow aritmético em tempo de execução será verificado pela VM; esta etapa verifica o intervalo de literais.

## 7. Arrays

- `DIM A(N)` declara array INTEGER; `DIM N$(N)` declara array STRING.
- `AS INTEGER`, `AS DOUBLE` ou `AS STRING` define explicitamente o tipo de elemento.
- Acesso indexado exige exatamente um índice INTEGER.
- Usar array sem índice como escalar é erro, exceto quando ele é passado a um parâmetro `nome()`.
- Usar variável escalar como array é erro.
- `nome(...)` é resolvido pelo símbolo: FUNCTION ou array.

## 8. Regras contextuais verificadas

- `EXIT FOR`, `EXIT WHILE` e `EXIT DO` precisam estar dentro do laço correspondente.
- `LINE INPUT` exige destino STRING.
- `OPEN` exige nome de arquivo STRING.
- `LOCATE` e posições de `GET`/`PUT` exigem INTEGER.
- Canais de arquivo estão limitados a 1..16 nesta versão.
- `GOTO`, `GOSUB`, `ON ERROR GOTO`, `RESUME rótulo` e `RESTORE rótulo` validam a existência do rótulo no escopo atual.
- Rótulos duplicados no mesmo escopo são rejeitados.
- `SELECT CASE` exige expressões de `CASE` compatíveis com o tipo da expressão seletora. Listas, intervalos inclusivos e `CASE IS` relational são verificados. `CASE ELSE` pode aparecer uma vez e deve ser o último.
- `OPTION BASE 0/1` é permitido uma vez no nível superior e antes de qualquer DIM de array; sem ele, a base é zero.
- Nomes de intrínsecas, incluindo `INKEY$` e as novas funções de string, são reservados e não podem ser declarados, atribuídos ou usados como variáveis escalares.

## 9. Erros

`SEMANTIC_ERROR` distingue, entre outros:

- símbolo duplicado;
- incompatibilidade de tipos;
- array não declarado ou uso incorreto de array;
- subprograma inexistente ou tipo incorreto de chamada;
- quantidade/tipo de argumentos incorretos;
- rótulo duplicado ou inexistente;
- EXIT fora do laço correspondente;
- declaração GLOBAL inválida;
- canal de arquivo inválido;
- literal inteiro fora do intervalo;
- operação ou declaração inválida.

A primeira falha interrompe a análise e registra linha e coluna associadas ao nó quando disponíveis. Recuperação e diagnóstico de múltiplos erros ficam para uma etapa posterior.

## 10. Limitações explícitas desta etapa

- Não há ainda análise de fluxo para provar que uma FUNCTION atribui seu resultado em todos os caminhos.
- O analisador verifica os destinos de `READ`, mas ainda não correlaciona estaticamente a sequência `DATA` com o fluxo de `READ`/`RESTORE`.
- A análise de rótulos é lexical por escopo de programa/subprograma; a validação dinâmica de saltos e de tratamento de erros será responsabilidade da VM.
- A checagem de canais é estática quanto ao número, não quanto ao estado aberto/fechado em cada caminho de execução.
- Não há geração de bytecode nesta etapa.
- A recuperação para continuar após um erro semântico ainda não está implementada.

## 11. Testes isolados

```sh
make test-semantic
```

Executa lexer, parser, memória padrão e analisador semântico sobre programas em buffers de memória.

```sh
make test
```

Executa os três conjuntos independentes: lexer, parser e análise semântica.

## 12. Funções intrínsecas (etapa 12)

A análise semântica reconhece as funções internas de STRING e INTEGER antes
de tentar resolver uma expressão `nome(...)` como FUNCTION ou array. São
verificadas a quantidade e a tipagem dos argumentos de `LEN`, `LEFT$`,
`RIGHT$`, `MID$`, `INSTR`, `CHR$`, `ASC`, `STR$`, `VAL`, `SPACE$`, `STRING$`,
`ABS`, `SGN`, `MIN`, `MAX`, `SQR` e `RND`. `STRING$` aceita INTEGER e depois
INTEGER ou STRING. `MID$` aceita dois ou três argumentos; `INSTR` aceita duas
ou três; `RND` aceita zero ou um. Os nomes de intrínsecas (incluindo EOF,
SCREENWIDTH e SCREENHEIGHT) são reservados e não podem ser usados como nomes
de SUB/FUNCTION. Consulte `SPEC-INTRINSICS.md` para semântica detalhada.


## DATA, READ e RESTORE (etapa 15)

O analisador valida que cada item DATA seja literal INTEGER, DOUBLE ou STRING; literais inteiros respeitam o intervalo signed de 32 bits e literais DOUBLE são validados por conversão decimal. Os destinos de READ
são analisados como lvalues normais; seu tipo resolvido é anotado na AST para
que o codegen emita a instrução READ com o tipo esperado. Isso inclui variáveis
`DIM X AS STRING` sem sufixo `$` e elementos de arrays tipados. A correlação
entre a sequência dinâmica de READ/RESTORE e o conteúdo efetivo do pool é
verificada pela VM, que reporta incompatibilidade ou falta de dados em runtime.
Os rótulos de RESTORE são validados no escopo do programa ou procedimento.


## 11. Recursos da etapa 16

`ON expressão GOTO/GOSUB` exige seletor INTEGER e cada destino deve existir no
escopo atual. `RANDOMIZE` aceita zero ou uma expressão INTEGER. `DATE$`,
`TIME$` e `TIMER` são intrínsecas reservadas e somente leitura: não podem ser
atribuídas, declaradas com `DIM`/`GLOBAL` nem registradas como SUB/FUNCTION.
DATE$/TIME$ têm tipo STRING; TIMER tem tipo INTEGER. Os erros de serviço de
relógio são verificados em runtime pela VM (`VM_ERROR_CLOCK`).


## 10. Regras da etapa 17

`CASE expr TO expr` exige que ambos os limites tenham o tipo da expressão
seletora. `CASE IS op expr` aceita somente operadores relacionais (`=`, `<>`,
`<`, `>`, `<=`, `>=`) e exige mesmo tipo. Uma lista pode misturar valores
exatos, intervalos e comparadores.

`OPTION BASE` aceita apenas 0 ou 1, uma vez por programa, no bloco principal e
antes da primeira declaração de array. A escolha é aplicada também aos arrays
locais em SUB/FUNCTION.

`INKEY$` é uma intrínseca STRING sem argumentos; as demais novas intrínsecas
`UCASE$`, `LCASE$`, `LTRIM$`, `RTRIM$`, `TRIM$` e `REVERSE$` exigem exatamente
um argumento STRING. Veja `SPEC-KEYBOARD.md`.


## Stage 19 intrinsic signatures

The semantic analyzer reserves the Stage 19 built-ins against variable, SUB or
FUNCTION redeclaration. Signatures are: `GCD(INTEGER,INTEGER) -> INTEGER`,
`LCM(INTEGER,INTEGER) -> INTEGER`, `CLAMP(INTEGER,INTEGER,INTEGER) -> INTEGER`,
`ISODD(INTEGER) -> INTEGER`, `ISEVEN(INTEGER) -> INTEGER`,
`HEX$`/`OCT$`/`BIN$(INTEGER) -> STRING`, and
`HEXVAL`/`OCTVAL`/`BINVAL(STRING) -> INTEGER`.


## Stage 21 — regras adicionais de DOUBLE

As regras vigentes para DOUBLE são definidas em `SPEC-FLOATING-POINT.md`. A
variável sem declaração explícita continua INTEGER, e identificadores com `$`
continuam STRING. `AS DOUBLE` habilita o novo tipo em variáveis, arrays e
assinaturas de procedimento. INTEGER pode ser promovido a DOUBLE; a conversão
inversa não é implícita. `MOD`, `AND`, `OR`, `XOR` e `NOT` permanecem INTEGER.
