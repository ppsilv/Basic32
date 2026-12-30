# BASIC-32 — gerador de bytecode

O gerador recebe uma AST validada pela análise semântica e cria a representação de bytecode em memória. O bytecode é executado pela VM e persistido pelo módulo `bytecode_io`, usando o formato independente de plataforma descrito em `SPEC-BYTECODE-FILE.md`.

## 1. Arquivos

- `src/compiler/codegen.h`
- `src/compiler/codegen.c`
- `tests/codegen/test_codegen.c`

Dependências: `parser.h` para a AST e `memory.h` para alocação. O gerador não chama filesystem, console, vídeo, teclado, relógio nem APIs do sistema operacional.

## 2. Uso da API

```c
PARSER parser;
AST_NODE *program;
SEMANTIC semantic;
CODEGEN codegen;

parser_init(&parser, source_text);
program = (AST_NODE *)0;

if (parser_parse(&parser, &program)) {
    semantic_init(&semantic);
    if (semantic_analyze(&semantic, program)) {
        codegen_init(&codegen);
        if (codegen_generate(&codegen, program)) {
            /* codegen.bytecode contém as instruções e os descritores */
        }
        codegen_destroy(&codegen);
    }
    semantic_destroy(&semantic);
    ast_destroy(program);
}
parser_destroy(&parser);
```

A ordem recomendada é obrigatória no compilador completo: lexer/parser, análise semântica e então geração. A API de codegen recebe AST; ela não repete a análise semântica.

`codegen_destroy()` libera todos os vetores, nomes e textos que pertencem ao bytecode. Cada `B32_INSTRUCTION.text` e cada nome de procedimento/parâmetro são cópias próprias: depois de uma geração bem-sucedida, o buffer-fonte e a AST podem ser liberados.

## 3. Formato da instrução

Cada `B32_INSTRUCTION` possui:

- `opcode`: operação;
- `integer`: imediato inteiro com sinal;
- `operand`: índice, canal, classe de armazenamento ou destino de salto, conforme o opcode;
- `auxiliary`: flags, tipo, separador ou quantidade de argumentos, conforme o opcode;
- `text` e `text_length`: nome de variável/procedimento ou literal textual copiado;
- `line` e `column`: localização de origem.

Esta é uma representação intermediária em memória. A serialização portátil em disco é implementada por `bytecode_io.c`, que codifica explicitamente campos little-endian e nunca grava estruturas C nativas.

Literais STRING são preservados como fatias textuais originais, incluindo as aspas e escapes BASIC (`""`). Literais DOUBLE são preservados como texto decimal em `BC_PUSH_F64`; a VM faz a conversão para o tipo `double` ao executar a instrução.

## 4. Convenções de operandos

### Variáveis e arrays

- `LOAD_VARIABLE`, `STORE_VARIABLE`: `text` é o nome; `operand` é `B32_STORAGE_GLOBAL` ou `B32_STORAGE_LOCAL`.
- `LOAD_ARRAY`, `STORE_ARRAY`: mesmo formato de nome/armazenamento; o índice é avaliado na pilha.
- `PUSH_ARRAY_REFERENCE`: `text` identifica o array e `operand` a classe de armazenamento. Representa passagem por referência.
- `DECLARE_SCALAR`: nome em `text`, armazenamento em `operand`, tipo em `auxiliary`.
- `DECLARE_ARRAY`: limite superior inclusivo é avaliado na pilha; nome em `text`, armazenamento em `operand` e tipo de elemento em `auxiliary`.
- `LOAD_TEMPORARY` e `STORE_TEMPORARY`: índice temporário em `operand`. Temporários são separados por programa principal/procedimento.

A classe GLOBAL/LOCAL é explícita no bytecode. Variáveis do bloco principal são globais; dentro de SUB/FUNCTION são locais, exceto nomes declarados com `GLOBAL`, que usam armazenamento global.

### Expressões e pilha

- Literais e `LOAD_*` empilham um valor.
- `STORE_*` consome o valor (e o índice no caso de array).
- Operações binárias consomem dois operandos e empilham um resultado.
- Operações unárias consomem um operando e empilham um resultado.
- `DUPLICATE`, `POP` e `SWAP` manipulam o topo da pilha.
- Verdadeiro é -1; falso é 0. Saltos condicionais consomem a condição.
- `ADD` aceita INTEGER+INTEGER, DOUBLE/INTEGER em qualquer ordem, DOUBLE+DOUBLE ou STRING+STRING, conforme a tipagem validada. A VM promove operands numéricos para DOUBLE quando necessário.
- AND/OR/XOR são operações lógicas BASIC e retornam -1/0, não operações bit a bit.

`PUSH_I32.integer` contém o imediato assinado. O valor -2147483648 é emitido diretamente, sem tentar empilhar primeiro a magnitude positiva 2147483648.

### Saltos e rótulos

- `JUMP`, `JUMP_IF_FALSE`, `JUMP_IF_TRUE`, `GOSUB`, `SET_ERROR_HANDLER` e `RESUME_TO` usam `operand` como índice absoluto de instrução.
- Rótulos numéricos e simbólicos são resolvidos após a emissão da região correspondente (programa principal ou procedimento).
- Alvos não definidos e rótulos duplicados são rejeitados pelo gerador, mesmo que a análise semântica deva tê-los detectado antes.
- Laços e IF usam patching de endereços durante a emissão.

### SUB e FUNCTION

`B32_BYTECODE.procedures` é a tabela de procedimentos. Cada entrada contém nome, índice inicial (`entry`), tipo, lista de parâmetros e quantidade de temporários.

- Argumentos escalares são empilhados na ordem da declaração.
- Argumentos de array usam `PUSH_ARRAY_REFERENCE`.
- `CALL_SUB` e `CALL_FUNCTION` guardam o índice do descritor em `operand` e a quantidade de argumentos em `auxiliary`.
- O corpo principal termina com `HALT`; os corpos de procedimento são emitidos depois dele.
- Ao final de SUB é emitido `RETURN_SUB`.
- Ao final de FUNCTION é emitido `RETURN_FUNCTION`; o slot de retorno, nomeado como a função, é declarado antes do corpo e carregado antes do retorno.
- A instrução `RETURN_CONTEXT` permite que a VM retorne do contexto de retorno mais recente: GOSUB, caso exista um frame GOSUB no topo; caso contrário, a chamada SUB/FUNCTION ativa. Isso permite GOSUB dentro de procedimentos sem confundir pilhas de retorno.

### Limites de instrução BASIC e tratamento de erros

Cada instrução BASIC é cercada por `BC_STATEMENT_BEGIN` e `BC_STATEMENT_END`. Ambos carregam o mesmo `statement_id`, permitindo à VM localizar o início/fim lógico de uma instrução que tenha sido traduzida para muitos opcodes. `BC_SET_ERROR_HANDLER` instala ou desabilita (flag `auxiliary`) o handler do escopo atual. `BC_LOAD_ERR` e `BC_LOAD_ERR_STRING` carregam os intrínsecos `ERR` e `ERR$`. `BC_RESUME`, `BC_RESUME_NEXT` e `BC_RESUME_TO` implementam as três formas de retomada. Consulte `SPEC-ERRORS.md`.

### Console, vídeo e arquivos

- `PRINT_VALUE`: valor a imprimir está na pilha; `auxiliary` contém separador (`NONE`, `COMMA`, `SEMICOLON`) e a flag `B32_PRINT_TO_FILE`; `operand` contém o canal quando aplicável. `NONE` significa finalizar a linha.
- `PRINT_NEWLINE`: imprime linha vazia; `operand` e `auxiliary` selecionam canal/arquivo quando aplicável.
- `INPUT_VALUE`: empilha o valor lido. `operand` é canal (0 para console); os bits baixos de `auxiliary` indicam tipo; flags indicam prompt, arquivo, LINE INPUT, início e fim do comando. `text` guarda o prompt literal original quando presente. `B32_INPUT_BEGIN` marca o primeiro alvo e `B32_INPUT_END` marca o último, permitindo que alvos múltiplos compartilhem a mesma linha.
- `CLEAR_SCREEN` e `LOCATE` representam operações abstratas; a VM chamará a interface de vídeo/console correspondente, nunca a API de plataforma diretamente.
- `OPEN_FILE`, `CLOSE_FILE`, `GET_VALUE` e `PUT_VALUE` representam operações abstratas de arquivo. A VM usará exclusivamente `fs.h`.

Flags públicas:

- `B32_INPUT_TYPE_MASK`
- `B32_INPUT_HAS_PROMPT`
- `B32_INPUT_FROM_FILE`
- `B32_INPUT_LINE_MODE`
- `B32_INPUT_BEGIN`
- `B32_INPUT_END`
- `B32_PRINT_TO_FILE`

## 5. Instruções atualmente geradas

O gerador suporta:

- Literais INTEGER, DOUBLE, STRING, TRUE e FALSE;
- variáveis escalares, atribuições e expressões unárias/binárias;
- arrays DIM, leitura, escrita e passagem por referência;
- PRINT, INPUT e LINE INPUT;
- CLS e LOCATE;
- OPEN, CLOSE, PRINT em arquivo, GET e PUT;
- IF/ELSE, FOR/NEXT, WHILE/WEND, DO/LOOP e EXIT;
- SELECT CASE com alternativas exatas, intervalos inclusivos e `CASE IS` relacional;
- SUB, FUNCTION, chamadas e recursão (por descritor de procedimento);
- GOTO, GOSUB, RETURN, END e STOP;
- ON expressão GOTO/GOSUB com tabela de destinos indexada em 1;
- RANDOMIZE com ou sem expressão-semente;
- intrínsecas DATE$, TIME$, TIMER, INKEY$, UCASE$, LCASE$, LTRIM$, RTRIM$, TRIM$ e REVERSE$ via BC_CALL_INTRINSIC;
- ON ERROR GOTO, ON ERROR GOTO 0, RESUME, RESUME NEXT e RESUME label;
- rótulos numéricos e simbólicos.

## 6. Limitações explícitas

- O gerador pressupõe análise semântica bem-sucedida. A API não recebe nem verifica o objeto `SEMANTIC`.
- O tratamento de erro é traduzido com marcadores de instrução, identificadores estáveis e destinos de handler; a política de salvar/restaurar estado de execução pertence à VM.
- A convenção de operandos é definida aqui para guiar a VM; até sua implementação, não deve ser tratada como formato executável estável.

## 7. Testes

```sh
make test-codegen
make test
```

A suíte verifica sequência/precedência de expressões, literais DOUBLE, strings, IF, laços, EXIT, arrays, parâmetros por referência, procedimentos, chamadas, saltos, SELECT CASE, I/O, flags globais, propriedade dos textos, limite INTEGER mínimo e geração do pool DATA/READ/RESTORE.


## 8. SELECT CASE e execução integrada

A etapa 5 acrescentou um teste de execução real de `SELECT CASE`. Esse teste identificou que, após falhar em todos os testes de um `CASE`, o fluxo precisava saltar sobre o corpo daquele bloco e seguir para o próximo `CASE`. O gerador agora emite e resolve esse salto de continuação, além dos saltos de seleção e de saída. Uma regressão adicional verifica também o caminho `CASE ELSE`: o caso padrão deve ser alcançável após todas as comparações falharem, sem emitir um salto que o ignore.


## 9. Integração de arrays na VM (etapa 7)

As instruções de array definidas nesta especificação agora são executadas pela VM. `DECLARE_ARRAY` consome o limite superior inclusivo (INTEGER) da pilha; `integer` carrega o limite inferior selecionado por `OPTION BASE` (0 ou 1), `operand` identifica armazenamento GLOBAL/LOCAL, `text` o nome e `auxiliary` o tipo de elemento. `LOAD_ARRAY` consome um índice e empilha o elemento; `STORE_ARRAY` consome primeiro o valor e depois o índice; `PUSH_ARRAY_REFERENCE` empilha uma referência retida ao objeto do array. A VM valida em tempo de execução os limites e o tipo do elemento.


## Filesystem bytecode (Stage 10)

`BC_OPEN_FILE` carries the channel in `operand` and the OPEN mode token in
`auxiliary`; the filename is evaluated on the value stack. `BC_CLOSE_FILE`
closes the channel in `operand`, or all channels when its close-all flag is set.
`BC_PRINT_VALUE` and `BC_PRINT_NEWLINE` use `B32_PRINT_TO_FILE` and the channel
number in `operand`. File `BC_INPUT_VALUE` instructions use
`B32_INPUT_FROM_FILE` and the channel in `operand`. `BC_GET_VALUE` and
`BC_PUT_VALUE` carry the channel in `operand`; `BC_EOF_FILE` consumes the
channel expression from the stack and pushes BASIC TRUE (-1) or FALSE (0).

## 10. Funções intrínsecas (etapa 12)

Chamadas para a biblioteca interna são emitidas como `BC_CALL_INTRINSIC`.
`operand` contém o identificador `B32_INTRINSIC`; `auxiliary` contém a
quantidade de argumentos. Os argumentos são compilados da esquerda para a
direita e empilhados antes da chamada. A VM consome a quantidade informada e
empilha um resultado. A resolução de intrínsecas ocorre antes da busca por
SUB/FUNCTION ou array. Consulte `SPEC-INTRINSICS.md`.


## 11. DATA, READ e RESTORE (etapa 15)

Antes de emitir instruções, o gerador percorre a AST em ordem lexical e constrói
um pool de `B32_DATA_ITEM`. Itens DATA não geram código executável. O pool é
único para o programa e inclui itens declarados no corpo principal e em
SUB/FUNCTION, preservando a ordem do arquivo-fonte.

`BC_READ_DATA` usa `operand` para indicar o tipo esperado (`INTEGER` ou
`STRING`); ao executar, a VM consome o próximo item do pool e verifica tipo.
`BC_RESTORE_DATA` usa `operand` como índice do próximo item DATA; `RESTORE`
sem argumento usa índice zero. Um RESTORE com rótulo é resolvido pelo
gerador para a posição do pool associada ao rótulo no escopo correspondente.

O gerador anota os destinos READ com o tipo resolvido pela análise semântica.
Assim, `DIM NOME AS STRING` funciona sem exigir o sufixo `$`, e arrays
tipados também podem ser destinos de READ. Strings DATA são desserializadas
a partir do literal BASIC, incluindo a regra de aspas duplicadas (`""`).

A VM gera erro `OUT_OF_DATA` quando READ ultrapassa o pool e `DATA_TYPE`
quando o tipo do item não corresponde ao destino. Ambos são erros de runtime
e podem ser tratados por `ON ERROR GOTO`.


## 12. Desvios indexados e RANDOMIZE (etapa 16)

`AST_ON_BRANCH` compila o seletor uma única vez e compara uma cópia com cada
índice de destino (1..N). Em caso de correspondência, remove o seletor e emite
`BC_JUMP` ou `BC_GOSUB`. Sem correspondência, remove o seletor e segue para
a instrução após ON. Para GOSUB, um salto de continuação é colocado após cada
chamada para evitar cair no próximo teste quando o destino retornar.

`AST_RANDOMIZE` emite `BC_RANDOMIZE`: operand 0 solicita uma semente ao serviço
de relógio; operand 1 consome um INTEGER da pilha. A semente é normalizada
para os 31 bits inferiores e zero é convertido em 1. O opcode não executa
chamadas de sistema; o backend é acessado somente pela VM via `clock.h`.

DATE$, TIME$ e TIMER são emitidos como `BC_CALL_INTRINSIC` com zero argumentos
e IDs `B32_INTR_DATE`, `B32_INTR_TIME` e `B32_INTR_TIMER`.


## 12. SELECT CASE completo (etapa 17)

A expressão seletora é avaliada uma única vez e armazenada em um temporário.
Cada alternativa exata gera comparação de igualdade; um intervalo gera
`selector >= lower AND selector <= upper`; `CASE IS` usa o opcode relacional
correspondente. Listas de alternativas em um mesmo CASE convergem para o corpo
do caso. Saltos de continuação pulam os corpos não selecionados; saltos de saída
levam ao ponto após `END SELECT`.

## 13. OPTION BASE (etapa 17)

O gerador lê o `AST_OPTION_BASE` do bloco principal antes de emitir instruções
e registra o limite inferior em cada `BC_DECLARE_ARRAY.integer`. O valor é 0
por padrão ou 1 após `OPTION BASE 1`. O campo é persistido no formato `.b32`
1.3; o carregador exige zero para bytecodes 1.0, 1.1 e 1.2.

## 14. Novas intrínsecas de string e teclado (etapa 17)

`INKEY$` é uma chamada sem argumentos (`BC_CALL_INTRINSIC`) e `UCASE$`,
`LCASE$`, `LTRIM$`, `RTRIM$`, `TRIM$` e `REVERSE$` recebem uma STRING. As
implementações ficam em `strings.c`; `INKEY$` consulta o contrato `B32_KEYBOARD`.


## Stage 19 intrinsic IDs

Stage 19 extends `BC_CALL_INTRINSIC` with the IDs `GCD`, `LCM`, `CLAMP`,
`ISODD`, `ISEVEN`, `HEX$`, `OCT$`, `BIN$`, `HEXVAL`, `OCTVAL` and `BINVAL`.
The opcode format is unchanged; the bytecode container minor version is 1.4.


## Stage 21 — literais DOUBLE

O codegen emite `BC_PUSH_F64` para `AST_FLOAT_LITERAL`, preservando a grafia
decimal no campo de texto da instrução. O opcode é parte do formato B32C 1.5.
As operações numéricas mistas usam os tipos anotados pela análise semântica;
consulte `SPEC-FLOATING-POINT.md` e `SPEC-BYTECODE-FILE.md`.
