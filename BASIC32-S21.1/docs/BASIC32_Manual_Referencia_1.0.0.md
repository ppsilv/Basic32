# BASIC-32 1.0.0
## Manual de Referência da Linguagem

**Referência oficial de comandos, instruções (statements), funções intrínsecas, operadores e ferramentas.**

Versão do produto: **1.0.0**  
Formato de bytecode: **B32C 1.5**  
Base documental: pacote `Versao1.0.zip`, incluindo o código-fonte, gramática, especificações e exemplos.

---

## Nota sobre a versão usada como referência

O arquivo `VERSION` e `src/driver/version.h` do pacote fornecido identificam a versão como **1.0.0**. Alguns documentos históricos que acompanham o código ainda contêm cabeçalhos ou textos referentes a **0.21.0 / Stage 21**. Para este manual, a identificação de release segue os arquivos de versão e as descrições de sintaxe foram conferidas contra o parser, o analisador semântico, o gerador de bytecode, a VM e as especificações presentes no próprio pacote.

Este manual descreve o dialeto implementado pelo BASIC-32. Não afirma compatibilidade integral com GW-BASIC, QuickBASIC ou qualquer outro dialeto BASIC.

## Sumário

1. Visão geral e convenções
2. Tipos de dados, variáveis e arrays
3. Operadores e expressões
4. Instruções BASIC (statements)
5. Procedimentos: SUB e FUNCTION
6. Funções intrínsecas
7. Valores internos: ERR e ERR$
8. Entrada, saída, arquivos e vídeo
9. Tratamento de erros
10. Ferramentas de linha de comando e depurador
11. Limites e observações de compatibilidade
12. Índice rápido de comandos e funções

---

# 1. Visão geral e convenções

BASIC-32 é uma linguagem BASIC compilada para bytecode portátil `.b32`, executado por uma máquina virtual. O projeto inclui lexer, parser, análise semântica estática, geração de bytecode, runtime, VM, depurador e backends de plataforma.

### 1.1 Formato dos programas

- Palavras-chave não diferenciam maiúsculas de minúsculas: `PRINT`, `Print` e `print` são equivalentes.
- Números de linha são opcionais. Quando usados, aparecem no início da linha e podem ser destinos de `GOTO`, `GOSUB` ou `RESTORE`.
- Também são aceitos rótulos simbólicos, definidos por um identificador seguido de `:` no início da linha.
- O caractere `:` pode separar mais de uma instrução na mesma linha.
- `REM` e apóstrofo (`'`) iniciam comentários até o fim da linha.
- Uma linha final sem quebra de linha também é aceita.

Exemplo:

```basic
10 REM Programa de exemplo
20 INICIO: DIM TOTAL AS DOUBLE
30 TOTAL = 2.5 : PRINT TOTAL
40 GOTO FIM
50 PRINT "Esta linha será pulada"
FIM: END
```

### 1.2 Identificadores

Um identificador começa com uma letra e pode conter letras, dígitos e `_`. O sufixo `$` é permitido para identificar uma variável STRING. O limite é de 31 bytes, incluindo o sufixo.

- `CONTADOR` — identificador sem sufixo; por padrão, INTEGER quando inferido.
- `NOME$` — identificador STRING.
- `VALOR` declarado com `DIM VALOR AS DOUBLE` — variável DOUBLE.
- O sufixo `#` **não** declara uma variável DOUBLE. O caractere `#` é usado na sintaxe de canais de arquivo, como `PRINT #1` e `INPUT #1`.

### 1.3 Literais

| Categoria | Exemplos | Observação |
|---|---|---|
| INTEGER | `0`, `25`, `-10` | Inteiro decimal com sinal de 32 bits. |
| DOUBLE | `2.1`, `-1.0`, `.5`, `2.` | Ponto decimal; deve existir pelo menos um dígito. |
| STRING | `"BASIC-32"`, `"A ""B"""` | Aspas internas são duplicadas. |
| Booleanos | `TRUE`, `FALSE` | `TRUE` vale `-1`; `FALSE` vale `0`. |

Notação exponencial em literais-fonte, como `1.25E3`, não faz parte da gramática desta versão.

---

# 2. Tipos de dados, variáveis e arrays

## 2.1 Tipos suportados

| Tipo | Características |
|---|---|
| `INTEGER` | Inteiro com sinal de 32 bits: -2147483648 a 2147483647. |
| `DOUBLE` | Ponto flutuante baseado no tipo `double` da implementação C. |
| `STRING` | Sequência dinâmica de bytes; não oferece semântica Unicode para índices ou funções de texto. |

## 2.2 Declaração com DIM

Sintaxe geral:

```basic
DIM nome
DIM nome AS INTEGER
DIM nome AS DOUBLE
DIM nome AS STRING
DIM nome$(limite)
DIM nome(limite) AS DOUBLE
```

Exemplos:

```basic
DIM IDADE AS INTEGER
DIM TEMPERATURA AS DOUBLE
DIM TITULO AS STRING
DIM TEXTO$(40)
DIM MEDIDAS(10) AS DOUBLE
```

`DIM` pode declarar mais de um item separado por vírgulas. A declaração explícita deve ser compatível com o tipo inferido pelo uso. O BASIC-32 permite inferência para variáveis não declaradas explicitamente: sem `$`, o padrão é INTEGER; com `$`, STRING. DOUBLE requer declaração explícita `AS DOUBLE`.

## 2.3 Arrays

Arrays são unidimensionais e homogêneos: INTEGER, DOUBLE ou STRING.

```basic
DIM CONTAGENS(10) AS INTEGER
DIM MEDIDAS(10) AS DOUBLE
DIM NOMES$(20) AS STRING
CONTAGENS(0) = 5
MEDIDAS(2) = 3.14159
NOMES$(1) = "ANA"
```

- `DIM A(10)` define o limite superior inclusivo.
- Base padrão: zero; `A(10)` contém índices `0` a `10` (11 elementos).
- `OPTION BASE 1` muda a base para um; nesse caso, `A(10)` contém os índices `1` a `10`.
- INTEGER inicializa com `0`, DOUBLE com `0.0` e STRING com string vazia.
- Acesso fora dos limites gera erro de runtime.
- Arrays podem ser locais ou globais; parâmetros array são passados por referência.

Arrays multidimensionais e `REDIM` não estão implementados.

## 2.4 Escopo e GLOBAL

Dentro de `SUB` e `FUNCTION`, variáveis são locais por padrão. `GLOBAL` declara que o procedimento acessará uma ou mais variáveis do escopo global.

```basic
TOTAL = 0

SUB ACUMULAR(VALOR)
    GLOBAL TOTAL
    TOTAL = TOTAL + VALOR
END SUB
```

Parâmetros escalares são passados por valor. Parâmetros array usam parênteses vazios na declaração e recebem referência ao array do chamador, por exemplo `SUB PROCESSAR(A())`.

---

# 3. Operadores e expressões

## 3.1 Operadores aritméticos

| Operador | Operação | Regra |
|---|---|---|
| `+` | Adição; também concatena duas STRINGs. | Para números, DOUBLE se algum operando for DOUBLE. |
| `-` | Subtração ou sinal unário negativo. | DOUBLE se algum operando for DOUBLE. |
| `*` | Multiplicação. | DOUBLE se algum operando for DOUBLE. |
| `/` | Divisão. | DOUBLE se algum operando for DOUBLE; com dois INTEGERs preserva a regra INTEGER. |
| `^` | Potência. | DOUBLE aceita expoentes fracionários e negativos; INTEGER mantém a regra de expoente não negativo. |
| `MOD` | Resto da divisão inteira. | Somente INTEGER. |

Exemplos:

```basic
DIM A AS DOUBLE
DIM B AS DOUBLE
A = 10 + 2.5
B = 2.0 ^ -2.0       ' B = 0.25
PRINT A, B
```

INTEGER é promovido automaticamente para DOUBLE quando o destino ou contexto é DOUBLE. Não existe conversão implícita de DOUBLE para INTEGER nem conversão implícita entre STRING e números.

## 3.2 Operadores relacionais

`=`, `<>`, `<`, `>`, `<=`, `>=`.

As comparações numéricas aceitam INTEGER e DOUBLE, inclusive em operação mista. O resultado é INTEGER: `-1` para verdadeiro e `0` para falso.

## 3.3 Operadores lógicos

`NOT`, `AND`, `OR` e `XOR` são operadores lógicos, não operadores bit a bit. Zero é falso; qualquer INTEGER diferente de zero é verdadeiro. O resultado lógico é normalizado para `-1` ou `0`.

## 3.4 Precedência (da maior para a menor)

1. Parênteses.
2. Potência `^`.
3. Sinal unário `+` e `-`.
4. Multiplicação `*`, divisão `/` e `MOD`.
5. Adição `+` e subtração `-`.
6. Comparações `=`, `<>`, `<`, `>`, `<=`, `>=`.
7. `NOT`.
8. `AND`.
9. `XOR`.
10. `OR`.

A potência é associativa à direita. Por isso, `-2^2` significa `-(2^2)`. Use parênteses quando desejar outra ordem.

---

# 4. Instruções BASIC (statements)

Esta seção lista as instruções aceitas pelo parser do BASIC-32. Palavras como `THEN`, `ELSE`, `TO`, `STEP`, `CASE`, `AS`, `INPUT`, `OUTPUT`, `APPEND` e `BINARY` também aparecem como partes de sintaxe; nem todas são instruções independentes.

## 4.1 Atribuição — LET opcional

```basic
[LET] variável = expressão
```

Atribui o resultado da expressão à variável ou elemento de array. `LET` é opcional.

```basic
LET CONTADOR = 10
TOTAL = CONTADOR + 5
NOME$ = "BASIC-32"
```

## 4.2 DIM — declaração

```basic
DIM nome [ (limite_superior) ] [ AS INTEGER | DOUBLE | STRING ]
```

Declara variável escalar ou array. Para DOUBLE, use `AS DOUBLE`; para STRING, pode usar `AS STRING` ou o sufixo `$`.

## 4.3 GLOBAL — acesso a variável global

```basic
GLOBAL nome [, nome ...]
```

Só é válido dentro de `SUB` ou `FUNCTION`. Faz o procedimento usar as variáveis globais indicadas em vez de criar variáveis locais com esses nomes.

## 4.4 PRINT — saída

```basic
PRINT [expressão { ; | , expressão } ...]
PRINT #canal, lista_de_expressões
```

Exibe dados no console ou grava texto em um arquivo aberto. `;` concatena itens sem separador; `,` usa separador/tabulação. Sem separador final, a instrução encerra a linha. `PRINT` sem argumentos produz uma linha em branco.

```basic
PRINT "TOTAL = "; TOTAL
PRINT #1, "TOTAL = "; TOTAL
```

## 4.5 INPUT — entrada por campos

```basic
INPUT variável [, variável ...]
INPUT "prompt"; variável [, variável ...]
INPUT #canal, variável [, variável ...]
```

Lê campos de uma linha e converte cada campo para o tipo do destino. Aceita INTEGER, DOUBLE e STRING. Campos STRING podem ser colocados entre aspas; vírgulas dentro de texto citado não separam campos.

```basic
INPUT "Informe a temperatura: "; TEMPERATURA
INPUT #1, ID, PRECO, DESCRICAO$
```

## 4.6 LINE INPUT — entrada de linha inteira

```basic
LINE INPUT variável_STRING
LINE INPUT "prompt"; variável_STRING
LINE INPUT #canal, variável_STRING
```

Lê uma linha inteira como STRING, preservando vírgulas e espaços. Não divide a linha em campos.

## 4.7 IF / THEN / ELSE — condição

Forma de linha única:

```basic
IF condição THEN instrução [ELSE instrução]
```

Forma em bloco:

```basic
IF condição THEN
    instruções
ELSE
    instruções
END IF
```

A forma de bloco aceita IFs aninhados. Não existe palavra-chave `ELSEIF`; use outro `IF` aninhado dentro do ramo `ELSE`.

## 4.8 FOR / TO / STEP / NEXT — repetição contada

```basic
FOR variável = início TO fim [STEP passo]
    instruções
NEXT [variável]
```

Executa um laço com variável de controle INTEGER. O passo padrão é 1; pode ser negativo. Se `NEXT` indicar uma variável, ela deve ser a mesma do `FOR` correspondente.

```basic
FOR I = 10 TO 1 STEP -1
    PRINT I
NEXT I
```

## 4.9 WHILE / WEND — repetição com teste no início

```basic
WHILE condição
    instruções
WEND
```

Repete o bloco enquanto a condição for verdadeira. Se a condição já for falsa no início, o corpo não é executado.

## 4.10 DO / LOOP — repetição com teste no final

```basic
DO
    instruções
LOOP
```

ou

```basic
DO
    instruções
LOOP WHILE condição
```

ou

```basic
DO
    instruções
LOOP UNTIL condição
```

O parser desta versão aceita a condição após `LOOP`: `WHILE` continua enquanto verdadeira; `UNTIL` encerra quando verdadeira. O corpo é executado pelo menos uma vez. A forma de teste antes do corpo (`DO WHILE ...`) não faz parte da sintaxe aceita nesta versão.

## 4.11 EXIT — saída antecipada de laço

```basic
EXIT FOR
EXIT DO
EXIT WHILE
```

Encerra imediatamente o laço correspondente. Só pode ser usado dentro do tipo de laço indicado.

## 4.12 SELECT CASE — seleção por casos

```basic
SELECT CASE expressão
CASE valor
    instruções
CASE valor1, valor2
    instruções
CASE IS operador expressão
    instruções
CASE limite_inferior TO limite_superior
    instruções
CASE ELSE
    instruções
END SELECT
```

Compara o seletor com as alternativas. `CASE` aceita um ou mais valores, intervalos e comparações com `IS`; `CASE ELSE` é o ramo padrão.

## 4.13 SUB — declaração de sub-rotina

```basic
SUB nome [(parâmetros)]
    instruções
END SUB
```

Define um procedimento sem valor de retorno. Parâmetros escalares são passados por valor; parâmetros array são declarados com `()` e passados por referência.

## 4.14 FUNCTION — declaração de função

```basic
FUNCTION nome [(parâmetros)] [AS INTEGER | DOUBLE | STRING]
    instruções
    nome = expressão_de_retorno
END FUNCTION
```

Define uma função que pode ser chamada dentro de expressões. O valor de retorno é atribuído a uma variável com o mesmo nome da função. A cláusula `AS` declara explicitamente o tipo de retorno.

## 4.15 CALL — chamada explícita de SUB

```basic
CALL nome [(argumentos)]
```

Chama uma sub-rotina previamente declarada. Funções são chamadas em expressões pelo nome seguido dos argumentos entre parênteses.

## 4.16 GOTO — desvio incondicional

```basic
GOTO número_de_linha
GOTO rótulo
```

Transfere a execução para uma linha numerada ou rótulo simbólico do mesmo escopo.

## 4.17 GOSUB / RETURN — sub-rotina por desvio

```basic
GOSUB número_de_linha
GOSUB rótulo
...
RETURN
```

`GOSUB` guarda o ponto de retorno e desvia. `RETURN` retorna ao ponto posterior ao `GOSUB` correspondente.

## 4.18 ON expressão GOTO / GOSUB — desvio indexado

```basic
ON seletor GOTO destino1, destino2, destino3
ON seletor GOSUB destino1, destino2, destino3
```

O seletor INTEGER é baseado em 1: `1` escolhe o primeiro destino, `2` o segundo, e assim por diante. Se o seletor for zero, negativo ou maior que a quantidade de destinos, a execução continua na próxima instrução.

## 4.19 END e STOP — encerramento

```basic
END
STOP
```

Encerram a execução do programa. `END IF`, `END SUB`, `END FUNCTION` e `END SELECT` são terminadores de blocos, não substitutos de `END`.

## 4.20 DATA — declaração de dados constantes

```basic
DATA 10, 2.5, "TEXTO"
```

Armazena itens INTEGER, DOUBLE e STRING para leitura posterior por `READ`. Os itens são coletados pela ordem em que aparecem no fonte.

## 4.21 READ — leitura de DATA

```basic
READ variável [, variável ...]
```

Consome os próximos itens do conjunto DATA e os atribui aos destinos. INTEGER pode ser promovido para DOUBLE; um item DOUBLE exige destino DOUBLE.

## 4.22 RESTORE — reposicionamento do cursor DATA

```basic
RESTORE
RESTORE número_de_linha
RESTORE rótulo
```

Sem destino, retorna ao primeiro item DATA. Com destino, reposiciona o cursor para o conjunto de dados associado à linha ou rótulo indicado.

## 4.23 OPEN — abertura de arquivo

```basic
OPEN nome_do_arquivo FOR INPUT AS #canal
OPEN nome_do_arquivo FOR OUTPUT AS #canal
OPEN nome_do_arquivo FOR APPEND AS #canal
OPEN nome_do_arquivo FOR BINARY AS #canal
```

Abre arquivo em um dos modos:

| Modo | Funcionamento |
|---|---|
| `INPUT` | Abre arquivo de texto existente para leitura. |
| `OUTPUT` | Cria ou trunca arquivo de texto para escrita. |
| `APPEND` | Cria, se necessário, e escreve no fim. |
| `BINARY` | Abre/cria arquivo binário para leitura e escrita por posição. |

Há até 16 canais simultâneos, `#1` a `#16`.

## 4.24 CLOSE — fechamento de arquivo

```basic
CLOSE #canal
CLOSE #canal1, #canal2
CLOSE
```

Fecha um ou mais canais. `CLOSE` sem argumentos fecha todos os canais abertos.

## 4.25 GET — leitura binária por posição

```basic
GET #canal, posição, variável
```

Lê um INTEGER de 32 bits ou uma STRING de um arquivo aberto em modo `BINARY`. As posições começam em 1. `GET` não implementa leitura de DOUBLE no formato binário atual.

## 4.26 PUT — gravação binária por posição

```basic
PUT #canal, posição, expressão
```

Grava INTEGER de 32 bits ou STRING em arquivo `BINARY`, a partir da posição indicada (base 1). `PUT` não implementa gravação de DOUBLE no formato binário atual.

## 4.27 ON ERROR GOTO — instalação de tratador

```basic
ON ERROR GOTO rótulo
ON ERROR GOTO número_de_linha
ON ERROR GOTO 0
```

Instala um tratador de erro no escopo atual. `ON ERROR GOTO 0` desabilita o tratador atual.

## 4.28 RESUME — retomada após erro

```basic
RESUME
RESUME NEXT
RESUME rótulo
```

- `RESUME`: repete a instrução BASIC que causou o erro.
- `RESUME NEXT`: continua após a instrução que falhou.
- `RESUME rótulo`: retoma a execução no destino indicado.

O tratador deve concluir seu trabalho e manter os contextos de chamada/GOSUB consistentes antes da retomada.

## 4.29 RANDOMIZE — semente do gerador aleatório

```basic
RANDOMIZE
RANDOMIZE expressão_INTEGER
```

Sem argumento, solicita uma semente ao serviço de relógio. Com argumento, utiliza a semente informada. `RND` usa um gerador pseudoaleatório determinístico por semente; não é indicado para segurança criptográfica.

## 4.30 OPTION BASE — base dos arrays

```basic
OPTION BASE 0
OPTION BASE 1
```

Seleciona a base dos índices dos arrays. Só aceita `0` ou `1`, deve aparecer no nível superior e antes da primeira declaração de array. O padrão é `0`.

## 4.31 CLS — limpar tela

```basic
CLS
```

Limpa a área de texto e, no backend ANSI de referência, posiciona o cursor no canto superior esquerdo.

## 4.32 LOCATE — posicionar cursor

```basic
LOCATE linha, coluna
```

Posiciona o cursor. Linha e coluna começam em 1.

## 4.33 COLOR — definir cores

```basic
COLOR primeiro_plano, fundo
```

Define cor do texto e cor de fundo. Os dois valores devem estar entre 0 e 15.

| Código | Cor | Código | Cor |
|---:|---|---:|---|
| 0 | Preto | 8 | Cinza escuro |
| 1 | Azul | 9 | Azul claro |
| 2 | Verde | 10 | Verde claro |
| 3 | Ciano | 11 | Ciano claro |
| 4 | Vermelho | 12 | Vermelho claro |
| 5 | Magenta | 13 | Magenta claro |
| 6 | Marrom | 14 | Amarelo |
| 7 | Cinza claro | 15 | Branco brilhante |

## 4.34 REM e comentário com apóstrofo

```basic
REM Este texto é comentário
' Este texto também é comentário
```

O conteúdo após `REM` ou `'` é ignorado até o fim da linha.

---

# 5. Procedimentos: SUB e FUNCTION

## 5.1 Regras gerais

- `SUB` não retorna um valor; `FUNCTION` retorna um valor.
- A declaração de procedimento fica no nível superior do programa; declarações aninhadas de SUB/FUNCTION não são aceitas.
- A chamada de procedimento pode ser recursiva.
- Parâmetros escalares são passados por valor.
- Arrays são recebidos por referência usando `nome()` na lista de parâmetros.
- Variáveis são locais por padrão dentro do procedimento; `GLOBAL` declara acesso a nomes do escopo global.
- Tipos de parâmetro podem ser indicados com `AS INTEGER`, `AS DOUBLE` ou `AS STRING`.

Exemplo:

```basic
FUNCTION DOBRO(X AS DOUBLE) AS DOUBLE
    DOBRO = X * 2.0
END FUNCTION

DIM RESULTADO AS DOUBLE
RESULTADO = DOBRO(2.5)
PRINT RESULTADO
```

---

# 6. Funções intrínsecas

As funções intrínsecas são fornecidas pelo runtime e têm nomes reservados, sem distinção entre maiúsculas e minúsculas. Não devem ser reutilizadas como nomes de variáveis, arrays, SUBs ou FUNCTIONs. A versão documentada oferece **41 funções/consultas intrínsecas**.

## 6.1 Funções de STRING

| Função | Sintaxe | Retorno e funcionamento |
|---|---|---|
| `LEN` | `LEN(texto$)` | INTEGER: quantidade de bytes da STRING. |
| `LEFT$` | `LEFT$(texto$, quantidade)` | STRING: primeiros bytes, até a quantidade disponível. |
| `RIGHT$` | `RIGHT$(texto$, quantidade)` | STRING: últimos bytes, até a quantidade disponível. |
| `MID$` | `MID$(texto$, início[, quantidade])` | STRING: extrai a partir da posição base 1; sem quantidade, retorna o restante. |
| `INSTR` | `INSTR(texto$, busca$)` | INTEGER: posição base 1 da primeira ocorrência; zero se não encontrar. |
| `INSTR` | `INSTR(início, texto$, busca$)` | INTEGER: busca a partir da posição base 1 indicada. |
| `CHR$` | `CHR$(código)` | STRING de um byte; código INTEGER de 0 a 255. |
| `ASC` | `ASC(texto$)` | INTEGER de 0 a 255 com o primeiro byte; string vazia gera erro. |
| `STR$` | `STR$(número)` | STRING decimal de um INTEGER; não insere espaço à esquerda para positivos. |
| `VAL` | `VAL(texto$)` | Converte texto decimal inteiro em INTEGER; não converte decimal DOUBLE. |
| `SPACE$` | `SPACE$(quantidade)` | STRING com a quantidade solicitada de espaços. |
| `STRING$` | `STRING$(quantidade, caractere)` | Repete um byte; caractere é INTEGER 0..255 ou STRING de um byte. |
| `UCASE$` | `UCASE$(texto$)` | Converte letras ASCII minúsculas para maiúsculas. |
| `LCASE$` | `LCASE$(texto$)` | Converte letras ASCII maiúsculas para minúsculas. |
| `LTRIM$` | `LTRIM$(texto$)` | Remove whitespace ASCII do início. |
| `RTRIM$` | `RTRIM$(texto$)` | Remove whitespace ASCII do final. |
| `TRIM$` | `TRIM$(texto$)` | Remove whitespace ASCII do início e do final. |
| `REVERSE$` | `REVERSE$(texto$)` | Retorna os bytes na ordem inversa. |

Observações sobre texto:

- Strings são sequências de bytes, não sequências Unicode.
- `LEN`, `LEFT$`, `RIGHT$`, `MID$` e `INSTR` trabalham com bytes.
- `INSTR` diferencia maiúsculas/minúsculas e usa posições base 1.
- `MID$` exige início maior ou igual a 1. Quantidade negativa gera erro.
- `SPACE$` e `STRING$` aceitam quantidade zero.
- As funções `LTRIM$`, `RTRIM$` e `TRIM$` reconhecem espaço, tabulação, CR, LF, form feed e vertical tab.
- `REVERSE$` inverte bytes individualmente; não preserva a ordem de caracteres Unicode multibyte.
- `VAL` aceita sinal opcional e whitespace ASCII externo, mas apenas inteiro decimal completo; caracteres extras ou estouro geram erro.

## 6.2 Funções matemáticas INTEGER

| Função | Sintaxe | Retorno e funcionamento |
|---|---|---|
| `ABS` | `ABS(n)` | INTEGER: valor absoluto; `ABS(-2147483648)` gera overflow. |
| `SGN` | `SGN(n)` | INTEGER: `-1` se negativo, `0` se zero, `1` se positivo. |
| `MIN` | `MIN(a, b)` | INTEGER: menor dos dois valores. |
| `MAX` | `MAX(a, b)` | INTEGER: maior dos dois valores. |
| `SQR` | `SQR(n)` | Raiz quadrada inteira, arredondada para baixo; argumento negativo gera erro. |
| `RND` | `RND()` | INTEGER pseudoaleatório entre 0 e 2147483647. |
| `RND` | `RND(limite)` | INTEGER pseudoaleatório entre 0 e `limite - 1`; limite deve ser positivo. |
| `GCD` | `GCD(a, b)` | Maior divisor comum não negativo; overflow se resultado positivo não couber em INTEGER. |
| `LCM` | `LCM(a, b)` | Mínimo múltiplo comum não negativo; retorna zero se algum argumento for zero. |
| `CLAMP` | `CLAMP(valor, mínimo, máximo)` | Limita o valor ao intervalo inclusivo; mínimo não pode exceder máximo. |
| `ISODD` | `ISODD(n)` | INTEGER booleano: `-1` se ímpar, `0` se não. |
| `ISEVEN` | `ISEVEN(n)` | INTEGER booleano: `-1` se par, `0` se não. |

Essas intrínsecas matemáticas são INTEGER. A presença do tipo DOUBLE na linguagem não altera automaticamente os contratos das intrínsecas antigas; elas não são funções matemáticas de ponto flutuante.

## 6.3 Conversão de bases

| Função | Sintaxe | Retorno e funcionamento |
|---|---|---|
| `HEX$` | `HEX$(n)` | STRING com o INTEGER em hexadecimal (base 16), dígitos maiúsculos. |
| `OCT$` | `OCT$(n)` | STRING com o INTEGER em octal (base 8). |
| `BIN$` | `BIN$(n)` | STRING com o INTEGER em binário (base 2). |
| `HEXVAL` | `HEXVAL(texto$)` | Converte texto hexadecimal para INTEGER. |
| `OCTVAL` | `OCTVAL(texto$)` | Converte texto octal para INTEGER. |
| `BINVAL` | `BINVAL(texto$)` | Converte texto binário para INTEGER. |

As funções de formatação não acrescentam prefixos nem preenchimento. Valores negativos recebem sinal `-`. As funções de leitura aceitam sinal opcional e whitespace ASCII externo; prefixos como `0x`, `0o` e `0b` não são aceitos. Dígitos inválidos e overflow geram erro.

## 6.4 Relógio e teclado

| Função | Forma | Retorno e funcionamento |
|---|---|---|
| `DATE$` | `DATE$` ou `DATE$()` | STRING com a data local no formato `MM-DD-YYYY`. |
| `TIME$` | `TIME$` ou `TIME$()` | STRING com a hora local no formato `HH:MM:SS` (24 horas). |
| `TIMER` | `TIMER` ou `TIMER()` | INTEGER: segundos desde a meia-noite local, de 0 a 86399. |
| `INKEY$` | `INKEY$` ou `INKEY$()` | STRING vazia se não houver tecla; caso contrário, retorna byte(s) da tecla de forma não bloqueante. |

`DATE$`, `TIME$`, `TIMER` e `INKEY$` são somente leitura. O backend de referência fornece relógio local; `RND` não é gerador criptográfico.

## 6.5 Arquivos e dimensões de tela

| Função | Sintaxe | Retorno e funcionamento |
|---|---|---|
| `EOF` | `EOF(canal)` | INTEGER: `-1` quando o canal está no fim do arquivo, `0` caso contrário. Canal deve ser legível (`INPUT` ou `BINARY`). |
| `SCREENWIDTH` | `SCREENWIDTH()` | INTEGER: número de colunas disponibilizadas pelo backend de vídeo. |
| `SCREENHEIGHT` | `SCREENHEIGHT()` | INTEGER: número de linhas disponibilizadas pelo backend de vídeo. |

`EOF` não consome o próximo byte. O backend ANSI de referência tenta usar `COLUMNS` e `LINES`; se não houver valores válidos, usa 80 colunas por 25 linhas.

---

# 7. Valores internos: ERR e ERR$

`ERR` e `ERR$` não são funções com argumentos. São valores somente leitura disponíveis para consultar o último erro de runtime capturado pelo mecanismo de tratamento de erros.

- `ERR` — código INTEGER do erro.
- `ERR$` — descrição textual do erro.

Não podem ser declarados nem receber atribuição. Exemplos:

```basic
ON ERROR GOTO TRATAR
X = 10 / 0
PRINT "CONTINUOU"
END

TRATAR:
PRINT "ERRO "; ERR; ": "; ERR$
RESUME NEXT
```

Códigos documentados do runtime:

| Código | Descrição |
|---:|---|
| 0 | Nenhum erro. |
| 1 | Falta de memória. |
| 2–3 | Overflow ou underflow da pilha de valores. |
| 4 | Overflow INTEGER de 32 bits. |
| 5 | Divisão por zero. |
| 6–8 | Tipo inválido, bytecode inválido ou opcode não suportado. |
| 9–10 | Falha de console ou limite de instruções excedido. |
| 11 | Expoente INTEGER negativo não suportado. |
| 12–13 | Overflow da pilha de chamadas ou incompatibilidade de RETURN. |
| 14–16 | Limite de array, limite inválido ou variável não é array. |
| 17–19 | Entrada indisponível, fim da entrada ou formato de entrada inválido. |
| 20–21 | Falha de vídeo ou parâmetro de vídeo inválido. |
| 22–26 | Falha de filesystem, canal, EOF, formato ou posição inválida. |
| 27–28 | RESUME sem erro ativo ou estado inválido do tratador. |

Falhas internas de integridade da VM, como bytecode inválido, corrupção de pilha e falta de memória, não são recuperáveis pelo próprio `ON ERROR`.

---

# 8. Entrada, saída, arquivos e vídeo

## 8.1 Console

- `PRINT` escreve no console.
- `INPUT` lê campos numéricos ou STRING.
- `LINE INPUT` lê uma linha completa em STRING.
- `INKEY$` consulta o teclado sem bloquear.

Sem prompt explícito, `INPUT` mostra `? `; `LINE INPUT` não mostra marcador. Valores numéricos inválidos produzem erro de entrada.

## 8.2 Arquivos de texto

```basic
OPEN "DADOS.TXT" FOR OUTPUT AS #1
PRINT #1, 123
PRINT #1, "TEXTO"
CLOSE #1

OPEN "DADOS.TXT" FOR INPUT AS #1
INPUT #1, NUMERO
INPUT #1, TEXTO$
CLOSE #1
```

`INPUT #` lê campos separados por vírgula; `LINE INPUT #` lê a linha toda. Canais vão de `#1` a `#16`. O modo `APPEND` escreve no final do arquivo.

## 8.3 Arquivos binários

```basic
OPEN "DADOS.BIN" FOR BINARY AS #1
PUT #1, 1, 12345
PUT #1, 5, "ABC"
GET #1, 1, NUMERO
GET #1, 5, TEXTO$
CLOSE #1
```

Posições são base 1. O formato armazena INTEGER signed 32-bit em quatro bytes little-endian e STRING com prefixo de comprimento de quatro bytes seguido dos bytes do texto. DOUBLE não faz parte do formato binário `GET/PUT` desta versão.

## 8.4 Vídeo

`CLS`, `LOCATE` e `COLOR` usam o serviço de vídeo da plataforma. As coordenadas começam em 1; cores usam a paleta de 0 a 15. `SCREENWIDTH()` e `SCREENHEIGHT()` consultam as dimensões reportadas pelo backend.

---

# 9. Tratamento de erros

O padrão é instalar um tratador com `ON ERROR GOTO`, consultar `ERR` e `ERR$` dentro do rótulo do tratador e usar uma das formas de `RESUME`.

```basic
ON ERROR GOTO FALHA
VALOR = 100 / DIVISOR
PRINT VALOR
END

FALHA:
PRINT "Falha: "; ERR$; " ("; ERR; ")"
RESUME NEXT
```

`ON ERROR GOTO 0` desativa o tratador no escopo atual. `RESUME` repete a instrução que falhou; `RESUME NEXT` passa à seguinte; `RESUME rótulo` continua no destino. O estado de pilha e de chamadas é restaurado pela VM antes da retomada. Efeitos externos já realizados (como texto gravado ou arquivo escrito) não são desfeitos.

---

# 10. Ferramentas de linha de comando e depurador

Esta seção trata do executável `basic32`, não de instruções dentro de um programa BASIC.

## 10.1 Linha de comando

| Comando/opção | Função |
|---|---|
| `basic32 programa.bas` | Compila o fonte e executa na VM. |
| `basic32 programa.b32` | Carrega e executa bytecode existente. |
| `-c`, `--compile-only` | Compila e grava `.b32`, sem executar. |
| `-o ARQUIVO.b32` | Define o nome do bytecode de saída; requer `-c`. |
| `-v`, `--verbose` | Mostra etapas de compilação/carregamento e execução. |
| `--dump-bytecode` | Lista as instruções de bytecode geradas ou carregadas. |
| `-g`, `--debug` | Inicia o depurador interativo. |
| `-h`, `--help` | Exibe a ajuda da linha de comando. |
| `--version` | Exibe a versão do BASIC-32. |

Exemplos:

```sh
basic32 examples/hello.bas
basic32 -c -o hello.b32 examples/hello.bas
basic32 hello.b32
basic32 --dump-bytecode examples/hello.bas
basic32 --debug examples/debugger.bas
```

## 10.2 Comandos do depurador

| Comando | Atalho | Função |
|---|---|---|
| `step` | `s` | Executa uma instrução BASIC e entra em SUB/FUNCTION chamadas. |
| `next` | `n` | Executa a instrução atual sem entrar em SUB/FUNCTION. |
| `finish` | `out` | Continua até o procedimento atual retornar. |
| `continue` | `c` | Continua até breakpoint ou fim do programa. |
| `break LINHA` | `b LINHA` | Define breakpoint por linha de fonte. |
| `delete LINHA` | `d LINHA` | Remove breakpoint. |
| `print NOME` | `p NOME` | Inspeciona variável ou limites de array. |
| `print ARRAY(ÍNDICE)` | — | Inspeciona um elemento de array. |
| `backtrace` | `bt` | Exibe a pilha de chamadas ativa. |
| `list` | `l` | Mostra a próxima linha de fonte. |
| `where` | `w` | Mostra arquivo, linha e coluna atuais. |
| `help` | `h` | Exibe ajuda do depurador. |
| `quit` | `q` | Encerra a sessão de depuração. |

O depurador aceita até 64 breakpoints por linha. O bytecode preserva linha e coluna, mas não incorpora o texto do fonte.

---

# 11. Limites e observações de compatibilidade

- Arrays são unidimensionais; não há `REDIM` nem arrays multidimensionais.
- Strings são sequências de bytes. Operações de texto não prometem comportamento Unicode.
- `AND`, `OR`, `XOR` e `NOT` são lógicos, não bit a bit.
- `FOR` usa variável de controle INTEGER, mesmo quando o programa também utiliza DOUBLE.
- Não há conversão implícita de DOUBLE para INTEGER nem de STRING para número/número para STRING.
- A notação exponencial em literais-fonte não é suportada.
- As intrínsecas matemáticas tradicionais (`ABS`, `SGN`, `MIN`, `MAX`, `SQR`, `RND`, `GCD`, `LCM`, `CLAMP`, `ISODD`, `ISEVEN`) operam sobre INTEGER; não há nesta versão biblioteca intrínseca de seno, cosseno, logaritmo ou raiz DOUBLE.
- `GET/PUT` binário trabalha com INTEGER e STRING, não DOUBLE.
- Existem 16 canais de arquivo simultâneos.
- O depurador não possui breakpoints condicionais, watch expressions ou execução reversa.
- O pacote fornecido inclui backend de referência Linux/POSIX/ANSI. Não inclui backend Windows, DOS ou embarcado.
- O formato `.b32` atual é B32C 1.5; o carregador aceita formatos minor 1.0 a 1.5. Um runtime antigo pode não executar bytecode que use recursos mais novos.

---

# 12. Índice rápido

## 12.1 Instruções BASIC em ordem alfabética

`CALL`, `CASE` (parte de SELECT), `CLOSE`, `CLS`, `COLOR`, `DATA`, `DIM`, `DO`, `ELSE` (parte de IF), `END`, `EXIT`, `FOR`, `FUNCTION`, `GET`, `GLOBAL`, `GOSUB`, `GOTO`, `IF`, `INPUT`, `LET`, `LINE INPUT`, `LOCATE`, `LOOP`, `NEXT`, `ON ERROR GOTO`, `ON ... GOTO`, `ON ... GOSUB`, `OPEN`, `OPTION BASE`, `PRINT`, `PUT`, `RANDOMIZE`, `READ`, `REM`, `RESTORE`, `RESUME`, `RETURN`, `SELECT CASE`, `STOP`, `SUB`, `WEND`, `WHILE`.

Terminações de bloco: `END IF`, `END SELECT`, `END SUB`, `END FUNCTION`; terminadores de laço: `NEXT`, `WEND`, `LOOP`.

## 12.2 Funções intrínsecas em ordem alfabética

`ABS`, `ASC`, `BIN$`, `BINVAL`, `CHR$`, `CLAMP`, `DATE$`, `EOF`, `GCD`, `HEX$`, `HEXVAL`, `INKEY$`, `INSTR`, `ISODD`, `ISEVEN`, `LCASE$`, `LCM`, `LEFT$`, `LEN`, `LTRIM$`, `MAX`, `MID$`, `MIN`, `OCT$`, `OCTVAL`, `REVERSE$`, `RIGHT$`, `RND`, `SCREENHEIGHT`, `SCREENWIDTH`, `SGN`, `SQR`, `SPACE$`, `STR$`, `STRING$`, `TIME$`, `TIMER`, `TRIM$`, `UCASE$`, `VAL`, `RTRIM$`.

Valores internos de leitura: `ERR` e `ERR$` (não são funções).

## 12.3 Palavras de sintaxe que não são instruções independentes

`APPEND`, `AS`, `BASE`, `BINARY`, `CASE`, `ELSE`, `ERROR`, `INPUT` (quando usado como modo de OPEN ou como parte de LINE INPUT), `IS`, `NEXT`, `OUTPUT`, `STEP`, `THEN`, `TO`, `WEND`, `LOOP` e os pares `END IF`, `END SUB`, `END FUNCTION`, `END SELECT` atuam como palavras de estrutura, modificadores ou terminadores conforme o contexto.

---

**Fim do Manual de Referência BASIC-32 1.0.0**
