# BASIC-32 — Stage 17: linguagem estruturada, arrays e teclado

## 1. Escopo

O Stage 17 amplia a linguagem com `SELECT CASE` completo, `OPTION BASE`,
intrínsecas adicionais de string e `INKEY$`. O teclado passa a ser um
subsistema obrigatório e independente da plataforma. O bytecode persistente
permanece no formato B32C 1.3.

## 2. SELECT CASE

Sintaxe suportada:

```basic
SELECT CASE EXPRESSAO
    CASE 1, 2, 3
        PRINT "EXATO"
    CASE 10 TO 20
        PRINT "INTERVALO"
    CASE IS >= 100
        PRINT "COMPARADOR"
    CASE ELSE
        PRINT "OUTRO"
END SELECT
```

Um CASE pode conter uma lista de valores exatos, intervalos inclusivos e
comparadores `IS` com `=`, `<>`, `<`, `>`, `<=` ou `>=`. A expressão seletora
é avaliada exatamente uma vez. Os limites e itens de cada alternativa devem
ter o mesmo tipo da expressão seletora. `CASE ELSE` é opcional, único e deve
ser o último.

O codegen salva o seletor em temporário e emite comparações e saltos. A AST
mantém nós distintos para valor exato, intervalo e comparação relacional.

## 3. OPTION BASE

`OPTION BASE 0` e `OPTION BASE 1` são permitidos no bloco principal, uma única
vez e antes da primeira declaração DIM de array. O padrão é zero. Com base 1,
`DIM A(N)` cria índices de 1 até N; com base 0 cria 0 até N. A regra vale para
arrays INTEGER e STRING, globais e locais, inclusive em chamadas recursivas.
Arrays passados por referência preservam os limites do objeto original.

O limite inferior é gravado no campo `integer` de `BC_DECLARE_ARRAY`. O
carregador valida o campo e o formato B32C 1.3 persiste esse valor.

## 4. Intrínsecas de texto

O Stage 17 acrescenta:

- `UCASE$`, `LCASE$`: conversão ASCII de caixa;
- `LTRIM$`, `RTRIM$`, `TRIM$`: remoção de whitespace ASCII;
- `REVERSE$`: inversão de bytes.

Strings continuam sendo sequências de bytes. Trim reconhece espaço, tab, CR,
LF, form feed e vertical tab. Nenhuma dessas funções implementa Unicode.

`TRIM$` remove ambos os lados; `LTRIM$` remove somente o início; `RTRIM$`
remove somente o final.

## 5. INKEY$ e teclado

`INKEY$` e `INKEY$()` consultam `B32_KEYBOARD` sem bloquear. Uma tecla retorna
uma STRING de um byte; ausência de tecla retorna STRING vazia; erro do backend
gera `VM_ERROR_KEYBOARD`. A VM e o compilador não chamam APIs de terminal ou
teclado. O contrato fica em `src/platform/keyboard/keyboard.h`, o despacho em
`keyboard.c` e o backend POSIX de referência em `keyboard_posix.c`.

## 6. Bytecode e compatibilidade

O formato B32C continua em minor 3. Os novos recursos usam IDs de intrínsecas
já previstos na versão 1.3 e o campo de base de `BC_DECLARE_ARRAY`. Não houve
nova mudança de layout ou incremento de versão nesta etapa. O runtime Stage 17
lê bytecodes 1.0, 1.1, 1.2 e 1.3; runtimes anteriores não reconhecem todos os
recursos 1.3.

## 7. Testes

A suíte Stage 17 inclui:

- parser: CASE exato/lista/intervalo/IS/ELSE e OPTION BASE;
- semântica: tipos, posição e unicidade de OPTION BASE, intrínsecas reservadas;
- codegen: seletor avaliado uma vez e saltos de casos;
- runtime: arrays base 1, funções de string e teclado simulado;
- driver: execução do fonte e round-trip `.bas` → `.b32` → execução.

Execute `make clean && make`. O Makefile também disponibiliza alvos
individuais como `test-parser`, `test-semantic`, `test-strings`, `test-keyboard`,
`test-vm` e `test-driver`.
