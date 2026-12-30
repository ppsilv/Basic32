# BASIC-32 — Biblioteca de funções intrínsecas (etapa 12)


> **Nota de status (Stage 20):** este documento começou como especificação da
> biblioteca da etapa 12 e recebeu adendos das etapas 16 e 19. As referências
> a recursos “futuros” nas seções históricas descrevem apenas o estado da etapa
> correspondente; a lista atual está no `README.md` e em `SPEC-STATUS.md`.


Esta etapa adiciona funções intrínsecas de STRING e INTEGER. Elas são
reconhecidas pela análise semântica, traduzidas pelo gerador para
`BC_CALL_INTRINSIC` e executadas por módulos de runtime independentes da VM.

## 1. Funções de STRING

| Função | Assinatura | Resultado e regras |
|---|---|---|
| `LEN` | `LEN(texto$)` | INTEGER; quantidade de bytes da string. |
| `LEFT$` | `LEFT$(texto$, quantidade)` | STRING; primeiros bytes, limitados ao tamanho disponível. |
| `RIGHT$` | `RIGHT$(texto$, quantidade)` | STRING; últimos bytes, limitados ao tamanho disponível. |
| `MID$` | `MID$(texto$, inicio[, quantidade])` | STRING; início baseado em 1; sem quantidade retorna o restante. |
| `INSTR` | `INSTR(texto$, busca$)` | INTEGER; posição baseada em 1 ou zero se não encontrado. |
| `INSTR` | `INSTR(inicio, texto$, busca$)` | INTEGER; busca a partir da posição baseada em 1. |
| `CHR$` | `CHR$(codigo)` | STRING de um byte; código entre 0 e 255. |
| `ASC` | `ASC(texto$)` | INTEGER entre 0 e 255; retorna o primeiro byte; string vazia gera erro. |
| `STR$` | `STR$(numero)` | STRING decimal com sinal quando negativo e sem espaço extra para positivos. |
| `VAL` | `VAL(texto$)` | INTEGER; aceita espaços ASCII externos e sinal decimal opcional. Não aceita lixo após os dígitos. |
| `SPACE$` | `SPACE$(quantidade)` | STRING com a quantidade solicitada de espaços. |
| `STRING$` | `STRING$(quantidade, caractere)` | Repete um byte; caractere pode ser INTEGER 0..255 ou STRING de exatamente um byte. |

As strings são sequências de bytes, não sequências Unicode. `LEN` retorna bytes;
`MID$`, `LEFT$`, `RIGHT$` e `INSTR` também operam em posições/quantidades de
bytes. `INSTR` é sensível a maiúsculas/minúsculas e retorna posições baseadas em
1. Uma busca vazia retorna a posição inicial solicitada; uma busca não
localizada retorna zero.

`LEFT$` e `RIGHT$` limitam a quantidade ao tamanho disponível. `MID$` exige
início maior ou igual a 1; início além do final retorna string vazia. Quantidades
negativas geram erro de runtime. `SPACE$` e `STRING$` aceitam quantidade zero.

`VAL` aceita apenas decimal inteiro com sinal opcional. String vazia, ausência
de dígitos ou caracteres não numéricos após o número geram
`VM_ERROR_NUMERIC_CONVERSION`; estouro do intervalo INTEGER gera
`VM_ERROR_INTEGER_OVERFLOW`.

`STR$` não insere o espaço à esquerda usado por algumas implementações BASIC
clássicas para números positivos.

## 2. Funções INTEGER

| Função | Assinatura | Resultado e regras |
|---|---|---|
| `ABS` | `ABS(numero)` | Valor absoluto; `ABS(-2147483648)` gera overflow. |
| `SGN` | `SGN(numero)` | -1 para negativo, 0 para zero, 1 para positivo. |
| `MIN` | `MIN(a, b)` | Menor dos dois inteiros. |
| `MAX` | `MAX(a, b)` | Maior dos dois inteiros. |
| `SQR` | `SQR(numero)` | Raiz quadrada inteira, arredondada para baixo; argumento negativo gera erro. |
| `RND` | `RND()` | Inteiro pseudoaleatório no intervalo 0..2147483647. |
| `RND` | `RND(limite)` | Inteiro pseudoaleatório no intervalo 0..limite-1; limite deve ser positivo. |

`RND` usa um gerador congruencial linear inteiro de 31 bits, sem biblioteca
matemática ou ponto flutuante. Cada instância da VM começa com semente 1, para
resultados reproduzíveis. A semente evolui por chamadas sucessivas. Uma futura
extensão poderá fornecer `RANDOMIZE` para inicialização explícita.

## 3. Tipagem estática

O analisador semântico valida quantidade e tipo dos argumentos antes da geração
de bytecode:

- funções de texto recebem STRING nos parâmetros indicados;
- funções numéricas recebem INTEGER;
- `STRING$` recebe INTEGER e depois INTEGER ou STRING;
- `INSTR` aceita STRING, STRING ou INTEGER, STRING, STRING;
- `MID$` aceita dois ou três argumentos;
- `RND` aceita zero ou um argumento.

Os nomes de intrínsecas não diferenciam maiúsculas/minúsculas. Uma chamada
reconhecida como intrínseca tem precedência sobre a resolução de arrays e
SUB/FUNCTION com o mesmo nome; por isso, esses nomes devem ser considerados
reservados para chamadas de função.

## 4. Arquitetura

- `src/runtime/strings.h` / `strings.c`: operações de STRING e conversão decimal.
- `src/runtime/mathint.h` / `mathint.c`: funções matemáticas INTEGER.
- `src/compiler/semantic.c`: validação estática de argumentos e retorno.
- `src/compiler/codegen.h` / `codegen.c`: enumeração e emissão de `BC_CALL_INTRINSIC`.
- `src/vm/vm.c`: desempilha argumentos, chama a rotina correspondente e empilha o resultado.

As rotinas de string devolvem buffers alocados pela interface `memory.h`; a VM
copia o resultado para um `B32_VALUE` e libera o buffer original. Os módulos de
runtime não dependem da VM nem do sistema operacional.

## 5. Erros de runtime

- `VM_ERROR_INVALID_INTRINSIC_ARGUMENT`: argumento fora do domínio (por exemplo,
  `LEFT$(s$, -1)`, `SQR(-1)`, `RND(0)` ou `STRING$(3, "AB")`).
- `VM_ERROR_NUMERIC_CONVERSION`: `VAL` recebeu texto que não é um inteiro decimal.
- `VM_ERROR_INTEGER_OVERFLOW`: resultado ou conversão fora do intervalo signed
  32-bit.
- `VM_ERROR_OUT_OF_MEMORY`: não foi possível criar uma string dinâmica.

Esses erros são recuperáveis por `ON ERROR GOTO`, conforme o contrato de
`SPEC-ERRORS.md`.

## 6. Testes

```sh
make test-strings
make test-mathint
make test-semantic
make test-vm
make test
```

`tests/runtime/test_strings.c` e `test_mathint.c` testam os módulos isoladamente.
`tests/vm/test_vm.c` testa a integração das funções por programas BASIC completos.


## 7. Intrínsecas de relógio (etapa 16)

| Nome | Forma | Retorno |
|---|---|---|
| `TIMER` | `TIMER` ou `TIMER()` | INTEGER: segundos desde meia-noite local (0..86399). |
| `DATE$` | `DATE$` ou `DATE$()` | STRING: `MM-DD-YYYY`. |
| `TIME$` | `TIME$` ou `TIME$()` | STRING: `HH:MM:SS` em formato de 24 horas. |

Essas funções não aceitam argumentos. Seus nomes são reservados, somente
leitura e não podem ser declarados como variáveis via `DIM`/`GLOBAL` nem como
SUB/FUNCTION. São implementadas pela camada `B32_CLOCK`, não por `strings.c`
ou `mathint.c`. `RANDOMIZE` é um comando (não uma função intrínseca): sem
argumento consulta a fonte de semente do relógio; com expressão INTEGER utiliza
a semente informada. Consulte `SPEC-CLOCK.md` e `SPEC-STAGE16.md`.


## 8. Funções de string adicionais (etapa 17)

| Função | Assinatura | Resultado e regras |
|---|---|---|
| `UCASE$` | `UCASE$(texto$)` | STRING com bytes ASCII `a`..`z` convertidos para `A`..`Z`. |
| `LCASE$` | `LCASE$(texto$)` | STRING com bytes ASCII `A`..`Z` convertidos para `a`..`z`. |
| `LTRIM$` | `LTRIM$(texto$)` | Remove espaço ASCII e caracteres de whitespace ASCII do início. |
| `RTRIM$` | `RTRIM$(texto$)` | Remove whitespace ASCII do final. |
| `TRIM$` | `TRIM$(texto$)` | Remove whitespace ASCII do início e do final. |
| `REVERSE$` | `REVERSE$(texto$)` | Retorna os bytes em ordem inversa. |

Whitespace para trim inclui espaço, tabulação, CR, LF, form feed e vertical
tab. Essas funções operam sobre bytes, não pontos de código Unicode. Para
`REVERSE$`, bytes multibyte UTF-8 são invertidos individualmente.

## 9. Teclado (etapa 17)

| Função | Forma | Retorno |
|---|---|---|
| `INKEY$` | `INKEY$` ou `INKEY$()` | STRING vazia se nenhuma tecla estiver disponível; caso contrário, STRING de um byte. |

`INKEY$` consulta o callback não bloqueante `B32_KEYBOARD`. Uma falha do
backend gera `VM_ERROR_KEYBOARD`. Sequências especiais podem ser reportadas
como vários bytes em consultas sucessivas, conforme o backend. O nome é
reservado e não pode ser declarado nem atribuído.


## Stage 19 additions

Integer helpers: `GCD(A,B)`, `LCM(A,B)`, `CLAMP(VALUE,LOWER,UPPER)`,
`ISODD(VALUE)` and `ISEVEN(VALUE)`. Base conversion helpers: `HEX$(VALUE)`,
`OCT$(VALUE)`, `BIN$(VALUE)`, `HEXVAL(TEXT)`, `OCTVAL(TEXT)` and
`BINVAL(TEXT)`. All values are signed 32-bit INTEGER or byte STRING as
appropriate; overflow and invalid arguments produce runtime errors. See
`SPEC-MATHINT.md` and `SPEC-INTEGER-CONVERSIONS.md`.
