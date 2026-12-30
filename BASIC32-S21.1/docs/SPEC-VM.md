# BASIC-32 — máquina virtual, pilha, arrays, entrada, vídeo, filesystem e erros (etapas 5 a 11)

Status: **núcleo da VM, chamadas SUB/FUNCTION, recursão e arrays INTEGER/DOUBLE/STRING implementados e testados**. A VM executa o conjunto de instruções implementado e documentado neste projeto; recursos ainda não implementados permanecem explicitamente pendentes.

## 1. Objetivos desta etapa

- Definir uma pilha de valores independente e testável.
- Executar instruções escalares INTEGER, DOUBLE e STRING.
- Aplicar aritmética INTEGER com verificação de overflow de 32 bits e operações DOUBLE.
- Executar operações lógicas, comparações e saltos.
- Suportar variáveis globais/locais escalares e arrays INTEGER/DOUBLE/STRING de uma dimensão.
- Alocar temporários independentes no programa principal e em cada frame de chamada.
- Executar SUB/FUNCTION com parâmetros escalares por valor e arrays por referência, chamadas aninhadas e recursão.
- Manter GOSUB/RETURN associado ao nível de chamada correto.
- Implementar PRINT/INPUT no console abstrato.
- Encaminhar CLS, LOCATE e COLOR à interface abstrata de vídeo.
- Consultar as dimensões reportadas pelo backend de vídeo.
- Encaminhar OPEN/CLOSE/INPUT#/PRINT#/EOF/GET/PUT à interface abstrata de filesystem.
- Implementar handlers de erro por escopo e retomada de instruções BASIC completas.
- Manter todas as chamadas específicas de plataforma fora do núcleo da VM.
- Consultar o teclado por uma interface não bloqueante para `INKEY$`.
- Aplicar limite inferior 0 ou 1 aos arrays conforme `OPTION BASE`.

## 2. Arquivos

- `src/vm/vm.h`: API e estruturas públicas da VM.
- `src/vm/vm.c`: ciclo de busca/execução e instruções já suportadas.
- `src/vm/vm_stack.h`: valores e interface da pilha.
- `src/vm/vm_stack.c`: valores dinâmicos, referências a arrays e pilha de operandos.
- `src/runtime/arrays.h` e `arrays.c`: armazenamento de arrays, limites e contagem de referências.
- `tests/runtime/test_arrays.c`: testes isolados do módulo de arrays.
- `src/platform/console/console.h`: contrato abstrato de console textual.
- `src/platform/console/console_stdio.c`: backend de console baseado na biblioteca C padrão.
- `src/platform/video/video.h` e `video.c`: contrato e despacho abstrato de vídeo.
- `src/platform/video/video_ansi.c`: backend de referência com sequências ANSI.
- `src/platform/filesystem/fs.h`, `fs.c`, `fs_stdio.c`: interface, despacho e backend stdio de filesystem.
- `src/platform/keyboard/keyboard.h`, `keyboard.c`, `keyboard_posix.c`: interface, despacho e backend POSIX de teclado.
- `tests/platform/test_video.c`: testes isolados da interface e backend de vídeo.
- `tests/vm/test_vm.c`: execução integrada lexer → parser → semântica → codegen → VM.
- `tests/vm/test_vm_stack.c`: testes isolados de valores e pilha.

## 3. Portabilidade e isolamento do sistema

`vm.c` não chama `printf`, `puts`, `getchar`, `fopen`, APIs de terminal ou chamadas do sistema operacional. Toda saída textual passa por `B32_CONSOLE`, declarado em `console.h`. Operações visuais passam por `B32_VIDEO`, declarado em `video.h`.

O backend `console_stdio.c` concentra o uso de `stdout`, `fwrite` e `fputc`. O backend `video_ansi.c` concentra as sequências ANSI e o acesso às variáveis de ambiente `LINES`/`COLUMNS`. Uma plataforma diferente deverá fornecer outra implementação de cada contrato, sem alterar o núcleo da VM.

A alocação passa por `b32_memory_alloc()` e `b32_memory_free()`. A VM e a pilha não chamam diretamente `malloc()` ou `free()`.

## 4. Modelo de valor

`B32_VALUE` representa:

- `B32_TYPE_INTEGER`: valor armazenado em `long`, mas sempre validado no intervalo BASIC-32 de -2147483648 a 2147483647.
- `B32_TYPE_DOUBLE`: valor armazenado em `double`.
- `B32_TYPE_STRING`: sequência dinâmica de bytes, com ponteiro e comprimento explícito.
- `B32_TYPE_ARRAY_REFERENCE`: referência retida a um objeto `B32_ARRAY`; usada internamente para parâmetros por referência, não é um tipo de variável BASIC atribuível.

Strings são copiadas independentemente ao duplicar valores, armazenar variáveis ou passá-las pela pilha. Isso implementa a semântica observável de passagem por valor; copy-on-write/contagem de referências permanece uma otimização futura.

A pilha é limitada a 65.536 valores por padrão. A API `b32_stack_init()` permite configurar outro limite. A capacidade cresce dinamicamente até esse limite.

`b32_stack_pop()` transfere o valor removido para o destino. O destino deve ter sido inicializado com `b32_value_init()` antes da chamada. Se o destino for NULL, o valor removido é destruído.

## 5. Inteiros e aritmética

O núcleo valida explicitamente o intervalo de 32 bits, mesmo quando `long` do compilador hospedeiro é maior que 32 bits.

- ADD, SUBTRACT, MULTIPLY: verificam overflow antes da operação.
- DIVIDE: divisão inteira com truncamento em direção a zero, implementada por magnitudes sem sinal para não depender da regra de divisão negativa da implementação C hospedeira.
- MODULO: resto com sinal do dividendo; divisão por zero gera erro.
- `-2147483648 / -1`: overflow.
- `-2147483648 MOD -1`: zero.
- POWER: quando ambos os operandos são INTEGER, mantém a regra histórica de expoente não negativo; `0^0` resulta em 1 e expoente negativo gera `VM_ERROR_NEGATIVE_EXPONENT`. Se pelo menos um operando for DOUBLE, a VM usa `pow()` e aceita expoentes fracionários ou negativos (por exemplo, `2.0 ^ -2.0` resulta em `0.25`); divisão por zero, domínio inválido ou estouro numérico geram erro.
- NEGATE: negar -2147483648 gera overflow.

Todos os erros guardam o índice do bytecode e, quando disponível, a linha e coluna BASIC de origem.

## 6. Lógica e comparações

- Comparações INTEGER, DOUBLE e STRING produzem -1 para verdadeiro e 0 para falso.
- AND, OR, XOR e NOT usam verdade lógica: zero é falso e qualquer valor diferente de zero é verdadeiro.
- Os resultados lógicos são normalizados para -1 ou 0.
- Comparações STRING são lexicográficas por bytes, sem dependência de locale.

## 7. Variáveis e temporários

`DECLARE_SCALAR`, `LOAD_VARIABLE` e `STORE_VARIABLE` suportam armazenamento GLOBAL e LOCAL. Arrays também possuem armazenamento GLOBAL/LOCAL, mas são acessados exclusivamente pelas instruções de array. Variáveis locais pertencem ao frame ativo. Nomes são comparados sem diferenciar maiúsculas/minúsculas. Variáveis numéricas começam em zero; strings começam vazias. Variáveis implícitas ainda não criadas são inicializadas sob demanda pelo sufixo `$` e pela inferência estática.

`LOAD_TEMPORARY` e `STORE_TEMPORARY` acessam os temporários do frame ativo; no programa principal, usam os temporários principais. Cada chamada recursiva possui um vetor independente.

## 8. Controle de fluxo

Suportados:

- NOP, HALT e STOP.
- JUMP.
- JUMP_IF_FALSE e JUMP_IF_TRUE (consomem a condição).
- GOSUB e RETURN_GOSUB, com registro da profundidade da chamada.
- CALL_SUB e CALL_FUNCTION.
- RETURN_SUB, RETURN_FUNCTION e RETURN_CONTEXT.
- RETURN_CONTEXT desempilha primeiro um GOSUB do mesmo nível; caso contrário, retorna do procedimento ativo.

Os endereços de salto são índices absolutos de instruções e são validados em execução. A pilha GOSUB é dinâmica. A pilha de chamadas aceita até 1024 frames ativos; ultrapassar esse limite gera `VM_ERROR_CALL_STACK_OVERFLOW`. Um retorno incompatível com o frame ativo gera `VM_ERROR_RETURN_MISMATCH`.

Há um limite padrão de 10.000.000 instruções por chamada de `vm_run()`, configurável por `vm_set_step_limit()`, para evitar que laços infinitos bloqueiem os testes ou o hospedeiro.

## 9. PRINT e console

`PRINT_VALUE` consome INTEGER, DOUBLE ou STRING e escreve pelo contrato `B32_CONSOLE`. DOUBLE é formatado com até 15 dígitos significativos; quando não há ponto decimal nem expoente, `.0` é acrescentado.

- Sem separador final: escreve nova linha.
- `;`: não acrescenta separador nem nova linha.
- `,`: chama a operação abstrata `tab` do console.

O backend stdio representa `tab` por `\t`. Um backend de terminal pode implementar zonas de impressão de outra forma, sem alterar `vm.c`.

`PRINT_NEWLINE` chama a operação abstrata de nova linha.

## 10. API mínima

```c
B32_CONSOLE console;
B32_VIDEO video;
B32_VM vm;

b32_console_init_stdio(&console);
b32_video_init_ansi(&video);
vm_init(&vm, &codegen.bytecode, &console);
vm_set_video(&vm, &video);
vm_set_step_limit(&vm, 1000000UL);

if (!vm_run(&vm)) {
    /* consultar vm.error, vm.error_line e vm.error_column */
}

vm_destroy(&vm);
```

A VM toma emprestado `B32_BYTECODE`; o objeto de bytecode deve permanecer válido até `vm_destroy()`.

## 11. Filesystem e tratamento de erros

A VM executa OPEN/CLOSE, PRINT #, INPUT #, LINE INPUT #, EOF(), GET e PUT pela interface `B32_FILESYSTEM`, declarada em `fs.h`. `fs_stdio.c` é o backend de referência; `vm.c` não chama diretamente `fopen`, `fread`, `fwrite`, `fseek` ou outras funções de filesystem. Consulte `SPEC-FILESYSTEM.md`.

O tratamento estruturado de erros é implementado: `ON ERROR GOTO`, `ON ERROR GOTO 0`, `RESUME`, `RESUME NEXT`, `RESUME label`, `ERR` e `ERR$`. Cada instrução BASIC é delimitada por `BC_STATEMENT_BEGIN`/`BC_STATEMENT_END`, permitindo a retomada no limite correto da instrução. Contextos são escopados por chamada e frames mais profundos podem ser suspensos enquanto um handler externo é executado. Consulte `SPEC-ERRORS.md`.

## 12. DATA, READ e RESTORE (etapa 15)

A VM mantém um cursor `data_index` no pool ordenado `B32_BYTECODE.data_items`.
`BC_READ_DATA` valida o tipo esperado, cria o valor e avança o cursor somente
quando o push na pilha tem sucesso. `BC_RESTORE_DATA` reposiciona o cursor;
`RESTORE` simples usa zero. Itens DATA declarados dentro de SUB/FUNCTION
participam do mesmo conjunto global, na ordem lexical do fonte. Rótulos usados
por RESTORE são resolvidos pelo codegen para índices desse conjunto.

`VM_ERROR_OUT_OF_DATA` indica que READ ultrapassou o conjunto;
`VM_ERROR_DATA_TYPE` indica incompatibilidade entre item e destino. Ambos são
erros recuperáveis pelo mecanismo `ON ERROR GOTO`. Não há conversão automática
entre INTEGER e STRING. A análise semântica anota o tipo real do destino,
inclusive declarações `DIM X AS STRING` sem sufixo `$`.

Para os detalhes dos frames de chamadas, consulte `SPEC-CALLS.md`.

## 12. Testes

```sh
make test-vm-stack
make test-arrays
make test-vm
make test
```

A suíte da VM usa console e vídeo falsos em memória e instala filesystem stdio somente nos testes que precisam de arquivos. Os programas passam pela cadeia real do compilador antes de serem executados. `INPUT_VALUE` atende tanto console quanto `INPUT #`/`LINE INPUT #`, de acordo com a flag `B32_INPUT_FROM_FILE`. A especificação de arquivos está em `SPEC-FILESYSTEM.md`.

## 13. Arrays (etapa 7)

Arrays de uma dimensão foram implementados no runtime/VM. O limite declarado é inclusivo e o índice inicial é sempre zero:

```basic
DIM VALUES(2) AS INTEGER
VALUES(0) = 10
VALUES(1) = 20
VALUES(2) = 30
```

`VALUES(2)` possui três elementos, com índices válidos `0`, `1` e `2`. Arrays STRING usam o sufixo `$` ou declaração explícita `AS STRING`:

```basic
DIM NAMES$(10) AS STRING
NAMES$(0) = "ANA"
```

Todos os elementos INTEGER começam em zero e todos os elementos STRING começam vazios. O limite superior negativo gera `VM_ERROR_INVALID_ARRAY_BOUND`. Qualquer acesso com índice negativo ou maior que o limite superior gera `VM_ERROR_ARRAY_BOUNDS`, tanto em leitura quanto em escrita.

Arrays podem ser globais ou locais. Um array global permanece alocado até `vm_destroy()`. Um array local pertence ao frame da chamada que o declarou e é liberado quando o frame termina. Portanto, chamadas recursivas possuem arrays locais independentes.

Parâmetros de array usam a notação BASIC `V()` ou `V$()` e são passados por referência:

```basic
SUB CHANGE(V())
    V(0) = V(0) + 1
END SUB
```

A chamada `CALL CHANGE(VALUES)` compartilha o objeto do array original. A alteração feita dentro do procedimento é visível ao chamador. Parâmetros de array só aceitam um argumento que seja um array declarado do mesmo tipo de elemento.

A propriedade do armazenamento é controlada por contagem de referências no módulo `runtime/arrays.c`. O frame local que recebe um parâmetro retém a referência; ao sair do frame, ela é liberada. Isso também permite chamadas aninhadas que repassam o mesmo array sem copiar seus elementos.

Arquivos desta etapa:

- `src/runtime/arrays.h` e `src/runtime/arrays.c`: armazenamento tipado, acesso, limites e contagem de referências;
- `src/vm/vm_stack.h` e `src/vm/vm_stack.c`: valor ARRAY_REFERENCE e retenção/liberação ao copiar/destruir valores;
- `src/vm/vm.c`: declaração, leitura, escrita e passagem de arrays;
- `tests/runtime/test_arrays.c`: testes isolados do módulo de arrays;
- `tests/vm/test_vm.c`: testes integrados com programas BASIC.

Limitações desta etapa: somente arrays de uma dimensão; não há arrays de arrays, `REDIM`, retorno de arrays por FUNCTION, cópia de arrays nem arrays como elementos de outros arrays. Arrays são passados por referência, conforme a especificação da linguagem. O gerenciamento não depende de APIs do sistema operacional.

Testes adicionais:

```sh
make test-arrays
make test-vm
make test
```

## 14. Entrada pelo console (etapa 8)

`INPUT_VALUE` lê do callback `B32_CONSOLE.read_char`. `auxiliary` combina tipo, prompt, modo de linha e marcadores de início/fim do comando. `B32_INPUT_BEGIN` limpa qualquer campo pendente; `B32_INPUT_END` descarta campos restantes após o último alvo. O prompt está em `text` como literal BASIC ainda delimitado por aspas e é decodificado antes de exibição. Para INPUT sem prompt, a VM exibe `? `; LINE INPUT sem prompt não exibe marcador.

Em INPUT, uma linha é dividida em campos delimitados por vírgula. Campos STRING podem ser citados; aspas duplicadas representam uma aspa e vírgulas dentro das aspas não delimitam campos. Campos não citados têm espaços/tabulações exteriores removidos. INTEGER aceita sinal decimal opcional e deve caber no intervalo assinado de 32 bits; DOUBLE aceita entrada decimal validada por `strtod`. LINE INPUT devolve toda a linha como STRING, preservando os bytes e espaços do conteúdo.

O buffer é dinâmico, e CR, LF e CRLF são normalizados como fim de linha. A pilha recebe o valor lido; o `STORE_VARIABLE` ou `STORE_ARRAY` seguinte grava o destino. A conversão não escreve diretamente em variáveis, mantendo o bytecode e a VM consistentes com os stores normais.

`VM_ERROR_INPUT_UNAVAILABLE`, `VM_ERROR_INPUT_EOF` e `VM_ERROR_INPUT_FORMAT` identificam ausência de callback, EOF e campo inválido. Erros de backend usam `VM_ERROR_CONSOLE`. Campos inválidos geram erro de runtime; repetição automática do prompt não está implementada. Erros recuperáveis, inclusive os de entrada, podem ser entregues ao tratador `ON ERROR` conforme `SPEC-ERRORS.md`.

## 14. Vídeo (etapa 9)

A VM executa `BC_CLEAR_SCREEN`, `BC_LOCATE`, `BC_SET_COLOR`, `BC_SCREEN_WIDTH` e `BC_SCREEN_HEIGHT` pela interface `B32_VIDEO`. O host instala o backend com `vm_set_video()`; a VM não escolhe nem inicializa um backend por conta própria. O backend ANSI de referência usa `LINES`/`COLUMNS` e retorna 25x80 como fallback. Consulte `SPEC-VIDEO.md` para a paleta, os contratos e as limitações do backend.


## Filesystem integration (Stage 10)

The VM receives a `B32_FILESYSTEM` using `vm_set_filesystem()`. It never calls
stdio or an operating-system file API directly. The VM implements the 16 BASIC
file channels, text line/field input, PRINT #, EOF(), and binary GET/PUT through
the abstract filesystem callbacks. See `SPEC-FILESYSTEM.md` for the external
file format and channel semantics.


## 15. Tratamento de erros (etapa 11)

A VM mantém um contexto de handler por escopo de chamada, um snapshot da pilha
no início da instrução BASIC e os frames/GOSUB suspensos quando um erro é
tratado por um handler de escopo externo. `RESUME` restaura e repete a
instrução completa; `RESUME NEXT` localiza o fim da instrução identificada e
continua depois dela; `RESUME label` salta ao endereço validado do rótulo.

Erros de runtime recuperáveis podem ser capturados. Falhas de integridade da
VM, falta de memória, bytecode inválido, limite de passos e erros dentro do
próprio handler são fatais. Efeitos externos já realizados (por exemplo,
bytes escritos em arquivo) não são desfeitos pela restauração da VM.
`ERR`/`ERR$` são somente leitura. Os detalhes e códigos estão em
`SPEC-ERRORS.md`.


## 16. Biblioteca intrínseca (etapa 12)

O opcode `BC_CALL_INTRINSIC` identifica uma função por `B32_INTRINSIC` no
operando e informa a quantidade de argumentos em `auxiliary`. Os argumentos
são avaliados da esquerda para a direita e removidos da pilha na ordem inversa
para preservar a ordem original. A operação empilha exatamente um resultado
INTEGER ou STRING. A lista de funções e suas regras está em
`SPEC-INTRINSICS.md`.

A VM inicializa o estado do gerador pseudoaleatório em 1 para cada instância.
`RND()` produz 0..2147483647 e `RND(n)` produz 0..n-1, exigindo n positivo.
A VM reporta `VM_ERROR_INVALID_INTRINSIC_ARGUMENT` para argumentos fora do
domínio e `VM_ERROR_NUMERIC_CONVERSION` para texto inválido passado a `VAL`.
Ambos podem ser capturados por `ON ERROR GOTO`.


## 17. Relógio e RANDOMIZE (etapa 16)

A VM recebe `B32_CLOCK` por `vm_set_clock()`. `DATE$` e `TIME$` chamam os
callbacks de texto e retornam STRING; `TIMER` retorna INTEGER no intervalo
0..86399. A VM valida a resposta e gera `VM_ERROR_CLOCK` se o serviço estiver
ausente ou falhar. O backend padrão é `clock_posix.c`; nenhum código de VM
chama `time()`, `localtime()`, `strftime()` ou `clock()` diretamente.

`BC_RANDOMIZE` com `operand = 1` consome um INTEGER da pilha como semente;
com `operand = 0`, obtém uma semente por `B32_CLOCK.random_seed`. Outros
operandos são bytecode inválido. A semente usa os 31 bits inferiores e zero
é normalizado para 1. `RND` continua sendo implementado por `mathint.c` e
utiliza o estado `random_state` da VM.

## 18. ON ... GOTO/GOSUB (etapa 16)

O codegen emite comparações do seletor com os índices de destino iniciados em
1. `BC_JUMP_IF_FALSE` escolhe o próximo teste; o ramo correspondente usa
`BC_JUMP` ou `BC_GOSUB`. O seletor é removido em todos os caminhos. Se não
houver correspondência, a execução continua após ON. No caso GOSUB, o endereço
de retorno é a instrução seguinte ao `BC_GOSUB`, que é um salto de continuação
para depois da tabela de testes.


## 12. Arrays com OPTION BASE (etapa 17)

`BC_DECLARE_ARRAY.integer` contém a base do array: zero por padrão ou um após
`OPTION BASE 1`. `vm_declare_array()` encaminha os limites para
`b32_array_create_bounds()`. `B32_ARRAY` armazena `lower_bound`, `upper_bound`
e `count`; a conversão para índice físico subtrai o limite inferior e todas
as leituras/escritas validam ambos os limites. O mesmo opcode funciona para
arrays globais e locais.

## 13. Teclado e INKEY$ (etapa 17)

A VM não usa `getchar`, `read`, `select` ou `termios`. `vm_set_keyboard()`
instala um `B32_KEYBOARD`; `INKEY$` consulta o callback não bloqueante e produz
uma string de um byte, string vazia quando não há tecla ou
`VM_ERROR_KEYBOARD` quando o backend falha. O contrato e o backend POSIX estão
documentados em `SPEC-KEYBOARD.md`.

## 14. Intrínsecas de string (etapa 17)

`UCASE$`, `LCASE$`, `LTRIM$`, `RTRIM$`, `TRIM$` e `REVERSE$` são despachadas
para funções puras em `runtime/strings.c`. As conversões de maiúsculas/minúsculas
são ASCII; trim remove espaço, tab, CR, LF, form feed e vertical tab; reverse
inverte bytes, não caracteres Unicode.


## Stage 19 runtime additions

The VM dispatches integer helpers (`GCD`, `LCM`, `CLAMP`, `ISODD`, `ISEVEN`)
and base conversion intrinsics (`HEX$`, `OCT$`, `BIN$`, `HEXVAL`, `OCTVAL`,
`BINVAL`) through `BC_CALL_INTRINSIC`. Formatting/parsing logic lives in
`runtime/strings.c` and `runtime/mathint.c`; the VM does not call operating
system APIs for these operations. The VM debugging API also exposes step-over,
step-out, call-frame/backtrace and array-element inspection to the debugger.


## Stage 21 — valores DOUBLE

A VM representa `B32_TYPE_DOUBLE` com `double` em `B32_VALUE`, suporta
variáveis globais/locais, temporários, arrays e valores de retorno DOUBLE.
Operações aritméticas promovem INTEGER quando o outro operando é DOUBLE.
`BC_PUSH_F64` converte o texto decimal validado para `double` na execução.
`PRINT` usa até 15 dígitos significativos; ver `SPEC-FLOATING-POINT.md`.
