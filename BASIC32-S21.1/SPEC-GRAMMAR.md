# BASIC-32 — Gramática sintática de referência (Stage 21)

Este documento define a gramática de referência da versão 0.21.0 e usa os tipos
de token publicados em `src/compiler/lexer.h`. As produções descrevem a sintaxe
aceita atualmente; restrições semânticas e limitações restantes são indicadas
neste documento e em `SPEC-SEMANTIC.md`. `SPEC-PARSER.md` é um registro histórico
da etapa 2 e não deve ser usado como lista atual de recursos ausentes.

A gramática é EBNF sobre o fluxo de tokens. Palavras-chave são insensíveis a maiúsculas/minúsculas porque essa normalização é responsabilidade do lexer. `END IF`, `END SUB`, `END FUNCTION`, `LINE INPUT`, `ON ERROR GOTO` e `ON expressão GOTO/GOSUB` são sequências de tokens, não tokens compostos.

## 1. Convenções

- `A = B` define uma produção.
- `|` significa alternativa.
- `[ ... ]` significa opcional.
- `{ ... }` significa repetição zero ou mais vezes.
- `(* ... *)` é comentário desta gramática.
- Terminais escritos em maiúsculas representam tipos `TOKEN_*` do lexer.
- `IDENTIFIER`, `INTEGER_LITERAL`, `FLOAT_LITERAL`, `STRING_LITERAL` e `LINE_NUMBER` representam tokens com valor associado.
- `EOL` encerra uma linha física; `COLON` pode separar instruções na mesma linha.

## 2. Programa e linhas

```ebnf
program             = { line }, EOF ;

line                = [ LINE_NUMBER ], [ label_definition ],
                      [ statement_list ], EOL
                    | EOL ;

statement_list      = statement, { COLON, statement } ;
```

O número de linha é metadado opcional no início da linha física. Uma linha pode conter apenas número, apenas instrução, instruções separadas por `:`, ou estar vazia. `EOF` encerra o programa; o lexer sintetiza `EOL` para a última linha não vazia sem terminador físico.

Rótulos simbólicos são definidos por identificador seguido de `:` no início da linha, depois do número de linha opcional. A instrução pode vir na mesma linha (`ERRO: PRINT ERR$`) ou em linha posterior:

```ebnf
label_definition    = IDENTIFIER, COLON ;
```

Um rótulo não pode ter o mesmo nome de uma palavra-chave reservada. O escopo e a unicidade dos rótulos serão verificados semanticamente.

## 3. Instruções

```ebnf
statement           = simple_statement
                    | block_statement ;

simple_statement    = assignment_statement
                    | declaration_statement
                    | global_statement
                    | print_statement
                    | input_statement
                    | line_input_statement
                    | call_statement
                    | goto_statement
                    | gosub_statement
                    | return_statement
                    | stop_statement
                    | end_statement
                    | cls_statement
                    | color_statement
                    | locate_statement
                    | data_statement
                    | read_statement
                    | restore_statement
                    | open_statement
                    | close_statement
                    | file_get_statement
                    | file_put_statement
                    | on_error_statement
                    | on_branch_statement
                    | randomize_statement
                    | option_base_statement
                    | resume_statement
                    | exit_statement
                    | rem_statement ;

block_statement     = if_statement
                    | for_statement
                    | while_statement
                    | do_statement
                    | sub_declaration
                    | function_declaration
                    | select_statement ;

assignment_statement = [ LET ], lvalue, EQUAL, expression ;

lvalue              = IDENTIFIER
                    | IDENTIFIER, LEFT_PAREN, expression, RIGHT_PAREN ;

declaration_statement = DIM, identifier_list, [ AS, type_name ] ;
identifier_list     = declaration_item, { COMMA, declaration_item } ;
declaration_item    = IDENTIFIER
                    | IDENTIFIER, LEFT_PAREN, expression, RIGHT_PAREN ;
type_name           = INTEGER | STRING ;

global_statement    = GLOBAL, IDENTIFIER, { COMMA, IDENTIFIER } ;
```

Para arrays, a expressão em `DIM A(upper)` define o maior índice inclusivo. Portanto, `DIM A(100)` contém 101 elementos com índices de 0 a 100. A forma `DIM A(upper) AS type` declara o tipo dos elementos; sem `AS`, o sufixo `$` seleciona STRING e a ausência do sufixo seleciona INTEGER.

`DIM name AS type` declara escalar. A declaração explícita e a inferência pelo primeiro uso devem concordar; conflito de tipos é erro semântico.

## 4. Saída e entrada

```ebnf
print_statement     = PRINT, [ [ file_number, COMMA ], print_list ] ;
print_list          = print_item, { print_separator, print_item }, [ print_separator ] ;
print_item          = expression ;
print_separator     = COMMA | SEMICOLON ;

input_statement     = INPUT, [ [ STRING_LITERAL, SEMICOLON ], input_targets ]
                    | INPUT, file_number, COMMA, input_targets ;
line_input_statement = LINE, INPUT, [ [ STRING_LITERAL, SEMICOLON ], input_target ]
                     | LINE, INPUT, file_number, COMMA, input_target ;
input_targets       = input_target, { COMMA, input_target } ;
input_target        = lvalue ;

file_number         = HASH, INTEGER_LITERAL ;

cls_statement       = CLS ;
color_statement     = COLOR, expression, COMMA, expression ;
locate_statement    = LOCATE, expression, COMMA, expression ;
```

A forma de console `INPUT "prompt"; variable` usa `STRING_LITERAL` como prompt. A entrada de arquivo é diferenciada por `#` após `INPUT`/`LINE INPUT`. `PRINT #canal, ...` escreve no arquivo; `PRINT` sem `#` escreve no console.

A semântica exata das zonas de impressão separadas por vírgula (largura da zona e avanço de linha) pertence à especificação do runtime/console, não à gramática. `SCREENWIDTH()` e `SCREENHEIGHT()` são funções intrínsecas sem argumentos que retornam, respectivamente, colunas e linhas disponíveis no backend de vídeo.

## 5. Controle de fluxo

```ebnf
if_statement        = single_line_if | block_if ;
single_line_if      = IF, expression, THEN, simple_statement,
                      [ ELSE, simple_statement ] ;
block_if            = IF, expression, THEN, EOL, block_body,
                      [ ELSE, EOL, block_body ], END, IF ;

for_statement       = FOR, IDENTIFIER, EQUAL, expression, TO, expression,
                      [ STEP, expression ], block_body, NEXT, [ IDENTIFIER ] ;

while_statement    = WHILE, expression, block_body, WEND ;

do_statement       = DO, [ WHILE, expression | UNTIL, expression ],
                      block_body,
                      LOOP, [ WHILE, expression | UNTIL, expression ] ;

select_statement    = SELECT, CASE, expression, EOL,
                      { case_clause },
                      END, SELECT ;
case_clause         = CASE, ELSE, EOL, block_body
                    | CASE, case_selector, { COMMA, case_selector },
                      EOL, block_body ;
case_selector       = IS, relational_operator, expression
                    | expression, [ TO, expression ] ;
relational_operator = EQUAL | NOT_EQUAL | LESS | GREATER
                    | LESS_EQUAL | GREATER_EQUAL ;
option_base_statement = OPTION, BASE, INTEGER_LITERAL ;
(* restrição semântica: o valor deve ser exatamente 0 ou 1 *)

block_body          = { line } ;
```

A produção `block_body` termina contextualmente no delimitador do bloco correspondente (`ELSE`, `END IF`, `NEXT`, `WEND`, `LOOP`, `CASE` ou `END SELECT`). O parser deverá implementar esse encerramento por conjunto de tokens de parada, não por uma regra EBNF isolada.

Quando uma linha numerada contém imediatamente um delimitador de bloco (por
exemplo, `170 NEXT X`), o número é registrado como rótulo BASIC no fim do corpo,
mas o token `NEXT` permanece para o parser do `FOR` que abriu o bloco. A mesma
regra é aplicada a `WEND`, `LOOP`, `ELSE` e `END IF` nos contextos de bloco.
Isso permite usar destinos `GOTO` em linhas numeradas que também encerram laços.

`FOR` aceita variável de controle INTEGER. Se `NEXT` trouxer identificador, ele deverá corresponder à variável do `FOR` aberto. `DO` pode testar condição no início, no fim, em ambos ou em nenhum dos pontos; a validação semântica/runtime determinará o comportamento.

Saídas antecipadas:

```ebnf
exit_statement      = EXIT, ( FOR | DO | WHILE ) ;
```

`EXIT` é uma instrução simples e só é válida dentro do laço correspondente.

## 6. Subprogramas e funções

```ebnf
sub_declaration     = SUB, IDENTIFIER, [ parameter_list ], EOL,
                      { line }, END, SUB ;

function_declaration = FUNCTION, IDENTIFIER, [ parameter_list ],
                       [ AS, type_name ], EOL,
                       { line }, END, FUNCTION ;

parameter_list      = LEFT_PAREN, [ parameter, { COMMA, parameter } ], RIGHT_PAREN ;
parameter           = IDENTIFIER
                    | IDENTIFIER, LEFT_PAREN, RIGHT_PAREN ;

call_statement      = CALL, IDENTIFIER, [ argument_list ] ;
argument_list       = LEFT_PAREN, [ expression, { COMMA, expression } ], RIGHT_PAREN ;

goto_statement      = GOTO, branch_target ;
gosub_statement     = GOSUB, branch_target ;
branch_target       = INTEGER_LITERAL | IDENTIFIER ;
return_statement    = RETURN ;
stop_statement      = STOP ;
end_statement       = END ;
```

Parâmetro escalar é passado por valor. Parâmetro array é escrito com parênteses vazios (`A()`) e passado por referência. Variáveis usadas dentro de SUB/FUNCTION são locais por padrão; `GLOBAL` declara acesso a variável global. Recursão é permitida.

O resultado de FUNCTION é atribuído a uma variável com o mesmo nome da função, respeitando o sufixo `$` ou o `AS type`. A chamada de função em expressão usa a produção `IDENTIFIER(argument_list)` em `primary_expression`; a distinção entre chamada de função e acesso a array é resolvida pela tabela de símbolos na análise semântica.

## 7. Desvios clássicos e dados

```ebnf
return_statement    = RETURN ;

data_statement      = DATA, [ data_item, { COMMA, data_item } ] ;
data_item           = ( [ MINUS ], ( INTEGER_LITERAL | FLOAT_LITERAL ) )
                    | STRING_LITERAL ;
read_statement      = READ, lvalue, { COMMA, lvalue } ;
restore_statement   = RESTORE, [ branch_target ] ;
rem_statement       = REM ;
```

O lexer já descarta o restante da linha após `REM`. `DATA` armazena constantes INTEGER, DOUBLE e STRING em uma sequência global ordenada pela posição no arquivo-fonte, inclusive quando aparecem dentro de SUB/FUNCTION. `READ` consome os itens na ordem, exigindo correspondência compatível: INTEGER DATA pode ser promovido a destino DOUBLE, mas DOUBLE DATA exige destino DOUBLE. `RESTORE` sem argumento volta ao primeiro item; com rótulo simbólico ou numérico reposiciona o cursor no ponto associado ao rótulo. Cada rótulo de restauração identifica a posição do conjunto DATA no seu escopo (programa principal ou procedimento).

## 8. Arquivos

```ebnf
open_statement      = OPEN, expression, FOR, open_mode, AS, file_number ;
open_mode           = INPUT | OUTPUT | APPEND | BINARY ;
close_statement     = CLOSE, [ file_number, { COMMA, file_number } ] ;
file_get_statement  = GET, file_number, COMMA, expression, COMMA, lvalue ;
file_put_statement  = PUT, file_number, COMMA, expression, COMMA, expression ;
```

`INPUT` aqui é o mesmo token usado na entrada de console; o contexto após `FOR` determina que é o modo de abertura. `GET` lê um INTEGER de 32 bits ou STRING conforme o tipo do destino. `PUT` grava um valor do tipo suportado. O formato binário será independente da representação nativa da máquina: inteiros signed 32-bit em little-endian; strings com comprimento prefixado, com formato a detalhar na especificação de runtime.

`EOF(canal)`, `DATE$`, `TIME$` e `TIMER` são funções/valores intrínsecos reconhecidos semanticamente como identificadores ou chamadas, não palavras-chave nesta versão do lexer. `DATE$` e `TIME$` retornam STRING; `TIMER` retorna INTEGER (segundos desde meia-noite).

## 9. Tratamento de erros

```ebnf
on_error_statement  = ON, ERROR, GOTO, branch_target ;
resume_statement    = RESUME, [ NEXT | branch_target ] ;
```

Quando `branch_target` é o literal numérico `0`, `ON ERROR GOTO 0` desabilita o handler atual; outros números e identificadores são destinos de handler. `ERR` e `ERR$` são intrínsecos somente para leitura disponibilizados pelo runtime. `ON ERROR GOTO label` instala o tratador; `ON ERROR GOTO 0` o desabilita no escopo atual. `RESUME` repete a instrução BASIC que falhou, `RESUME NEXT` continua após ela e `RESUME label` transfere o controle para o rótulo indicado. Consulte `SPEC-ERRORS.md` para o contrato de runtime.

## 10. Expressões

A gramática de expressões é adequada a um parser de precedência (Pratt) ou descida recursiva por níveis:

```ebnf
expression          = or_expression ;
or_expression       = xor_expression, { OR, xor_expression } ;
xor_expression      = and_expression, { XOR, and_expression } ;
and_expression      = not_expression, { AND, not_expression } ;
not_expression      = [ NOT ], relational_expression ;
relational_expression = additive_expression,
                        [ relational_operator, additive_expression ] ;
relational_operator = EQUAL | NOT_EQUAL | LESS | GREATER | LESS_EQUAL | GREATER_EQUAL ;
additive_expression = multiplicative_expression,
                      { ( PLUS | MINUS ), multiplicative_expression } ;
multiplicative_expression = unary_expression,
                            { ( MULTIPLY | DIVIDE | MOD ), unary_expression } ;
unary_expression    = [ PLUS | MINUS ], power_expression ;
power_expression    = primary_expression, [ POWER, unary_expression ] ;
primary_expression  = INTEGER_LITERAL
                    | FLOAT_LITERAL
                    | STRING_LITERAL
                    | TRUE
                    | FALSE
                    | IDENTIFIER
                    | IDENTIFIER, LEFT_PAREN, [ expression_list ], RIGHT_PAREN
                    | LEFT_PAREN, expression, RIGHT_PAREN ;
```

`TRUE` vale `-1`; `FALSE` vale `0`. Comparações e operadores lógicos produzem `-1` ou `0`. Comparações aceitam dois operandos numéricos, inclusive uma mistura de INTEGER e DOUBLE. Zero é falso e qualquer inteiro diferente de zero é verdadeiro em condições. A análise semântica verifica a compatibilidade de tipos; INTEGER pode ser promovido a DOUBLE, mas não há conversão automática entre números e STRING.

A precedência acima coloca potência acima do sinal unário (`-2^2` significa `-(2^2)`) e torna `^` associativo à direita. Em operações `+`, `-`, `*`, `/` e `^`, se qualquer operando for DOUBLE, o resultado é DOUBLE; caso contrário, permanecem as regras INTEGER. `MOD` e operadores lógicos continuam exigindo INTEGER. Consulte `SPEC-FLOATING-POINT.md`.

## 11. Desvios indexados e semente aleatória (etapa 16)

```ebnf
on_branch_statement = ON, expression, ( GOTO | GOSUB ),
                      branch_target, { COMMA, branch_target } ;
randomize_statement = RANDOMIZE, [ expression ] ;
```

O seletor de `ON` deve ser INTEGER. A seleção é baseada em 1: valor 1 escolhe
o primeiro destino, 2 o segundo, etc. Zero, valor negativo ou valor maior que
a quantidade de destinos não desvia e continua na instrução seguinte. `GOSUB`
retorna para depois da instrução `ON` quando o destino executa `RETURN`. Todos
os destinos devem existir no mesmo escopo de rótulos. `RANDOMIZE` sem argumento
obtém uma semente do backend de relógio; com argumento, exige expressão INTEGER.

## 12. Itens cobertos pelo lexer ainda não incorporados nesta gramática

- `TOK_ERROR` é token de diagnóstico, nunca parte de programa válido.
- `TOK_EOF`, `TOK_EOL`, `TOK_LINE_NUMBER`, `TOK_IDENTIFIER`, literais e pontuação são terminais estruturais.
- `TOK_TRUE` e `TOK_FALSE` são primárias de expressão.
- `TOK_SELECT`/`TOK_CASE`, `TOK_IS`, `TOK_OPTION` e `TOK_BASE` são incluídos acima.
- `TOK_OUTPUT`, `TOK_BINARY`, `TOK_APPEND` são modos de `OPEN`.

## 13. Decisões de linguagem consolidadas no Stage 20

1. IF de linha única aceita uma sequência de instruções separadas por `:` no
   ramo THEN e, quando presente, no ramo ELSE. A sequência inline termina no
   primeiro EOL; linhas BASIC subsequentes pertencem ao bloco externo.
2. Não existe palavra-chave `ELSEIF`. Em IF de bloco, um IF aninhado é escrito
   em uma linha de instrução após o `ELSE` (o formato `ELSE IF ...` na mesma
   linha não é aceito como delimitador especial).
3. Rótulos simbólicos e destinos numéricos são resolvidos semanticamente no
   escopo do programa principal ou do procedimento. Duplicidade, destino
   inexistente e referências cruzadas entre escopos são erros.
4. AND, OR, XOR e NOT são operadores lógicos, não operações bit a bit. Zero é
   falso, qualquer inteiro não zero é verdadeiro, e resultados lógicos são
   normalizados para -1 ou 0.
5. Strings são sequências de bytes. As funções atuais operam sobre bytes e não
   prometem semântica Unicode; suporte Unicode exigirá uma especificação e
   versão próprias.
6. Potência aceita expoente INTEGER não negativo; `0^0` resulta em 1. Expoente
   negativo gera `VM_ERROR_NEGATIVE_EXPONENT`; overflow gera
   `VM_ERROR_INTEGER_OVERFLOW`, conforme `SPEC-VM.md`.

A lista de recursos efetivamente implementados e os limites da versão atual
estão em `SPEC-STATUS.md`. Mudanças futuras devem atualizar esta gramática e
acrescentar testes de parser, semântica, codegen e execução.
