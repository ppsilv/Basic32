# BASIC-32 — Regra obrigatória de modularização e portabilidade

Esta regra é mandatória para todo o projeto, não apenas para o lexer.

## 1. Regra central

O compilador, a VM e o runtime não podem chamar diretamente APIs específicas do sistema operacional. Todo serviço externo deve ser acessado por uma interface própria em um cabeçalho `.h` e por uma implementação separada em `.c`.

Cada subsistema deve ter sua própria implementação em um único arquivo C por backend. Não misturar filesystem, console, vídeo, teclado ou relógio em um arquivo genérico de plataforma.

## 2. Subsistemas separados

Estrutura prevista:

```text
src/platform/
    filesystem/
        fs.h
        fs.c              # despacho genérico, sem chamadas nativas
        fs_stdio.c        # backend de referência baseado em stdio
        fs_posix.c        # alternativa futura
        fs_dos.c         # alternativa futura
        fs_win32.c       # alternativa futura
    console/
        console.h
        console.c          # despacho genérico, sem chamadas de SO
        console_stdio.c    # backend C stdio de referência
        console_posix.c
        console_dos.c
        console_win32.c
    video/
        video.h
        video_posix.c
        video_dos.c
        video_win32.c
    keyboard/
        keyboard.h
        keyboard_posix.c
        keyboard_dos.c
        keyboard_win32.c
    clock/
        clock.h
        clock_posix.c
        clock_dos.c
        clock_win32.c
    system/
        system.h
        system_posix.c
        system_dos.c
        system_win32.c
    memory/
        memory.h
        memory_stdlib.c
```

Apenas um backend de cada subsistema será ligado em uma compilação. Os outros arquivos são implementações alternativas, não dependências simultâneas.

## 3. Responsabilidades

- `fs`: abrir, fechar, ler, escrever, posicionar e consultar arquivos.
- `console`: entrada e saída textual padrão. Leitura de byte é usada por INPUT/LINE INPUT; captura de teclas/eventos sem linha continua sendo responsabilidade de `keyboard`.
- `video`: limpar tela, posicionar cursor, controlar atributos e, futuramente, pixels/modos gráficos.
- `keyboard`: obter teclas e eventos de teclado.
- `clock`: data, hora, temporização e contadores de tempo.
- `system`: argumentos, ambiente, diretório atual, encerramento e informações do sistema quando suportadas.
- `memory`: alocação, realocação e liberação usadas pelo runtime, permitindo instrumentação e substituição do alocador.

## 4. Dependências entre subsistemas

Um subsistema não deve acessar diretamente a implementação de outro. Por exemplo, vídeo não chama APIs de teclado; se uma operação precisar de teclado, usa `keyboard.h`. O runtime usa as interfaces públicas, nunca os arquivos de implementação específicos.

## 5. Regras para testes

Cada subsistema terá testes isolados. Os testes do lexer não precisam de filesystem, console da linguagem, vídeo ou VM. Os testes de um backend de plataforma poderão usar adaptadores/fakes quando for necessário testar o restante do código sem o sistema real.

## 6. Regra de revisão

Uma alteração que introduza chamada direta de API do sistema operacional em `compiler/`, `vm/` ou `runtime/` deve ser considerada regressão arquitetural e não deve ser aceita. A chamada deve ser movida para o arquivo `.c` do subsistema correspondente.

## 7. Relação com o gerador de bytecode e a VM

`compiler/codegen.c` produz apenas instruções abstratas. Instruções como `PRINT_VALUE`, `INPUT_VALUE`, `CLEAR_SCREEN`, `LOCATE`, `SET_COLOR`, `SCREEN_WIDTH`, `SCREEN_HEIGHT`, `OPEN_FILE`, `GET_VALUE`, `PUT_VALUE` e `EOF_FILE` não fazem chamadas ao sistema. A VM encaminha PRINT/INPUT de console ao contrato de console; CLS/LOCATE/COLOR e consultas de dimensões ao módulo de vídeo; OPEN/CLOSE, PRINT #, INPUT #, EOF e GET/PUT ao módulo filesystem. O isolamento por subsistema permanece obrigatório.

O gerador depende da abstração de memória (`memory.h`), não do backend específico. A camada `bytecode_io.c` persiste e carrega o bytecode com um formato binário definido campo a campo, sem serializar estruturas C diretamente; consulte `SPEC-BYTECODE-FILE.md`.

## 8. Contrato de console e entrada por linha (etapa 8)

O contrato textual está em `src/platform/console/console.h`. `console.c` contém somente o despacho genérico dos callbacks. `console_stdio.c` é o backend de referência baseado em stdio. A estrutura `B32_CONSOLE` fornece callbacks de escrita, nova linha, tabulação e leitura de um byte. O retorno de leitura é 0..255 para byte, -1 para EOF e -2 para erro.

A VM implementa `INPUT` e `LINE INPUT` sobre o callback abstrato `read_char`; não referencia `stdin`, `fgetc` ou APIs do sistema. A montagem de linhas, normalização CR/LF/CRLF, divisão de campos e conversão INTEGER são independentes da plataforma. O buffer de entrada é dinâmico e usa `memory.h`.

Os testes da VM usam console falso em memória. `tests/platform/test_console.c` testa isoladamente o despacho da interface. Para console padrão, a aplicação deve chamar `b32_console_init_stdio`; consoles de teste devem inicializar todos os callbacks explicitamente. Vídeo e filesystem são serviços separados. Os testes de arquivos usam diretórios e arquivos temporários criados pelo próprio teste; os testes da VM instalam o backend stdio por meio de `vm_set_filesystem()`.


## 9. Runtime de arrays (etapa 7)

`src/runtime/arrays.h` e `arrays.c` implementam arrays INTEGER/DOUBLE/STRING de uma dimensão, com limite superior inclusivo, índices iniciados em zero e contagem de referências. Esse módulo é lógica de runtime, não uma camada de sistema operacional; ele só usa `memory.h` para alocação. `vm.c` utiliza a API pública do módulo e não conhece detalhes da plataforma de memória. Arrays locais são liberados com o frame; globais, ao destruir a VM. Parâmetros de array retêm a referência ao objeto original e mantêm a semântica de passagem por referência.

## 10. Contrato de vídeo (etapa 9)

`src/platform/video/video.h` define `B32_VIDEO`; `video.c` implementa o despacho genérico, sem APIs de plataforma; `video_ansi.c` é o backend de referência. A aplicação hospedeira escolhe e instala o backend por `vm_set_video()`. A VM não contém sequências ANSI nem chamadas de terminal. Um porte substitui somente o backend de vídeo.

O contrato fornece limpeza, posição de cursor, atributos de cor e consulta de dimensões. `LOCATE` usa coordenadas iniciadas em 1. `COLOR` usa a paleta BASIC-32 de 0 a 15. `SCREENWIDTH()` e `SCREENHEIGHT()` retornam as dimensões reportadas. O backend ANSI usa `COLUMNS`/`LINES`, com 80x25 como fallback, porque não há uma consulta síncrona de tamanho ANSI universal e independente do modo de teclado.


## Filesystem boundary (Stage 10)

`src/platform/filesystem/fs.h` is the only public filesystem contract. `fs.c`
dispatches callbacks and `fs_stdio.c` is the reference stdio backend. Native
file APIs are forbidden in the compiler and VM. The VM owns the 16 BASIC file
channels and closes remaining handles during `vm_destroy()`.


## 11. Tratamento de erros (etapa 11)

O tratamento de erros é lógica do compilador/VM, não um backend de sistema.
`BC_STATEMENT_BEGIN`/`BC_STATEMENT_END` delimitam instruções BASIC; `vm.c`
mantém snapshots da pilha, contextos de handler por profundidade de chamada e
frames suspensos durante a execução do handler. Falhas recebidas dos contratos
de console, vídeo e filesystem podem ser entregues ao handler quando forem
recuperáveis. Nenhum novo acesso nativo ao sistema operacional foi introduzido.
Consulte `SPEC-ERRORS.md`.

## Biblioteca intrínseca (etapa 12)

As funções de string e matemática inteira residem em módulos independentes do
runtime: `strings.c` e `mathint.c`. A VM somente desempilha argumentos e chama
essas APIs através do opcode `BC_CALL_INTRINSIC`; as rotinas não dependem de
`B32_VM`, console, vídeo, filesystem ou APIs do sistema operacional. Buffers
de string usam a interface de memória substituível `memory.h`.


## 12. Driver e executável (etapa 13)

`src/driver/driver.c` coordena o pipeline e não conhece detalhes de backend.
A leitura do fonte passa pela interface `fs.h`; saída e entrada do programa
passam por `console.h`; vídeo é fornecido por `video.h`; alocação usa
`memory.h`. `src/driver/main.c` seleciona os backends de referência para este
build. Para portar, substituem-se os backends ligados, não o pipeline, o
compilador ou a VM. A leitura da fonte usa blocos e um buffer de memória
dinâmico; o driver rejeita NUL embutido em fonte textual.

## 13. Formato de bytecode persistente (etapas 14 a 17)

`src/compiler/bytecode_io.h/.c` serializa e carrega `B32_BYTECODE` campo a
campo. O formato `.b32` atual tem magic `B32C`, versão 1.5, cabeçalho explícito
de 36 bytes e CRC-32 do payload. Todos os campos multibyte usam little-endian;
não há escrita/leitura de `sizeof(struct)` nem dependência de padding,
endianness ou tamanho de `long` da plataforma. O Stage 20 não altera o layout
nem a versão do formato; o carregador continua aceitando minor 1.0 a 1.5. O Stage 21 adiciona `BC_PUSH_F64` e valores DOUBLE ao pool DATA.

O módulo utiliza exclusivamente `B32_FILESYSTEM` para entrada/saída e
`memory.h` para alocação. Foram adicionados os modos de backend
`B32_FS_MODE_BINARY_INPUT` (`rb`) e `B32_FS_MODE_BINARY_OUTPUT` (`w+b`). O
carregador verifica a versão, flags reservadas, CRC, truncamento, bytes extras,
limites de alocação, opcodes, destinos de salto e referências a procedimentos
antes de permitir que o bytecode alcance a VM. Consulte
`SPEC-BYTECODE-FILE.md`.

## 14. Driver com compilação persistente (etapa 14)

`basic32 -c source.bas` grava `source.b32`; `-o` seleciona outro destino.
`basic32 program.b32` carrega e executa o bytecode sem lexer/parser/codegen.
O driver pode também listar o bytecode carregado com `--dump-bytecode`. A
serialização/deserialização permanece desacoplada da VM e usa o mesmo contrato
de filesystem usado pelo restante do runtime.


## Etapa 15 — DATA, READ e RESTORE

O compilador constrói um pool DATA global em ordem lexical de fonte, incluindo
constantes definidas dentro de procedimentos. READ consome valores tipados;
RESTORE reposiciona o cursor no início ou no índice associado a um rótulo.
O bytecode `.b32` evoluiu para versão 1.1 com a seção DATA; a versão 1.2
acrescenta `BC_RANDOMIZE` e os identificadores DATE$/TIME$/TIMER. O carregador
continua aceitando arquivos 1.0, 1.1 e 1.2, dentro dos limites de cada versão.


## 16. Desvios indexados, RANDOMIZE e relógio (etapa 16)

`ON expressão GOTO/GOSUB` é compilado em comparações do seletor inteiro com
índices de destino iniciados em 1. Um seletor fora de 1..N consome o valor e
continua após a instrução; em GOSUB, o retorno segue para a instrução depois
do ON. `RANDOMIZE` emite `BC_RANDOMIZE`; uma semente explícita é reduzida aos
31 bits inferiores, e a forma sem argumento solicita a semente a `B32_CLOCK`.

O relógio é outro subsistema obrigatório e isolado: `clock.h` define callbacks,
`clock.c` faz despacho e valida respostas, e `clock_posix.c` é o backend de
referência. A VM recebe o contrato por `vm_set_clock()` e não chama diretamente
funções de relógio. `TIMER` retorna segundos desde meia-noite local; `DATE$`
retorna `MM-DD-YYYY`; `TIME$` retorna `HH:MM:SS`.

O formato `.b32` agora é 1.3. O cabeçalho e os registros mantêm seus tamanhos; a versão nova permite `INKEY$` e as intrínsecas de transformação de strings, além de usar `BC_DECLARE_ARRAY.integer` para transportar `OPTION BASE`. O carregador mantém compatibilidade retroativa com 1.0, 1.1 e 1.2, e rejeita os novos IDs/base não zero quando aparecem em versões anteriores.


## 17. SELECT CASE, OPTION BASE e teclado (etapa 17)

O codegen de `SELECT CASE` avalia o seletor uma vez e gera comparações para
valores exatos, intervalos inclusivos e `CASE IS` relacional. A semântica
verifica tipos, `CASE ELSE` único/final e validade dos operadores.

`OPTION BASE 1` é uma configuração de programa que altera o limite inferior
de arrays globais e locais; a configuração é serializada em
`BC_DECLARE_ARRAY.integer`. O runtime de arrays converte o índice BASIC para
o offset do buffer com base no `lower_bound`.

O teclado é um subsistema independente: `keyboard.h` é o contrato público,
`keyboard.c` faz o despacho e `keyboard_posix.c` contém as chamadas POSIX. A
VM só chama o callback por `B32_KEYBOARD`; `INKEY$` é não bloqueante.

As novas funções de strings residem em `runtime/strings.c` e não dependem da
VM ou de APIs do sistema operacional. Veja `SPEC-STAGE17.md`,
`SPEC-SELECT-CASE.md`, `SPEC-OPTION-BASE.md` e `SPEC-KEYBOARD.md`.


## Stage 18 debugger and diagnostics

The `src/debugger/` module interacts with the VM only through public debugger APIs and interacts with the user only through `B32_CONSOLE`. It does not call operating-system or terminal APIs. Compiler and runtime source diagnostics are rendered by the driver from the in-memory source buffer; compiler and VM modules remain presentation-free.


## Stage 19 modules

Stage 19 adds debugger step-over/step-out/backtrace and array-element
inspection, integer arithmetic helpers and base conversions. Distribution
files include `INSTALL.md`, `SPEC-DISTRIBUTION.md`, user and porting guides,
and `man/basic32.1`. Platform calls remain inside the relevant backend files.
