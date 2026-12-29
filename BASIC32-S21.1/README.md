# BASIC-32 — Stage 21: suporte a ponto flutuante

BASIC-32 é uma linguagem BASIC compilada para bytecode, com compilador, runtime
 e máquina virtual escritos em ANSI C / ISO C90. O projeto inclui lexer, parser,
análise semântica estática, gerador de bytecode, VM, funções intrínsecas,
depurador, executável de linha de comando, formato portátil `.b32` e backends
substituíveis para os serviços de plataforma.

Versão do projeto: **0.21.0**. O formato de bytecode atual é **B32C 1.5**.

O Stage 21 acrescenta o tipo `DOUBLE` (ponto flutuante), literais decimais,
aritmética mista INTEGER/DOUBLE, arrays DOUBLE, parâmetros e retornos DOUBLE,
`INPUT` e `DATA/READ` com valores decimais. A versão preserva o comportamento
INTEGER existente e continua carregando bytecodes B32C 1.0 a 1.5. O exemplo
`examples/floating_point.bas` demonstra os novos recursos.

A regra arquitetural obrigatória é que o compilador, o driver genérico e a VM
não chamam APIs específicas do sistema operacional. Filesystem, console,
vídeo, relógio, teclado e memória são acessados por interfaces próprias em
`src/platform/`; cada porte substitui o backend correspondente.

## Requisitos

- Compilador C com suporte a ANSI C / ISO C90.
- `make` (opcional, mas recomendado).

## Compilar e testar

```sh
make clean
make
```

O alvo padrão compila `build/basic32` e executa todas as suítes. Para compilar
somente o executável:

```sh
make basic32
```

Para compilação estrita:

```sh
make clean
make CFLAGS='-ansi -pedantic -Wall -Wextra -Werror -O2'
```

Para AddressSanitizer e UndefinedBehaviorSanitizer (quando disponíveis):

```sh
make clean
make CFLAGS='-ansi -pedantic -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer'
```

As suítes também podem ser executadas separadamente: `test-lexer`,
`test-parser`, `test-semantic`, `test-codegen`, `test-vm-stack`, `test-arrays`,
`test-strings`, `test-mathint`, `test-console`, `test-video`, `test-fs`,
`test-clock`, `test-keyboard`, `test-vm`, `test-bytecode-io`, `test-driver`,
`test-conformance`, `test-platform-boundaries`, `test-cli` e `test-install`.

## Executável `basic32`

Executar diretamente um fonte BASIC:

```sh
./build/basic32 examples/hello.bas
```

Compilar para bytecode sem executar:

```sh
./build/basic32 -c examples/hello.bas
./build/basic32 -c -o build/hello.b32 examples/hello.bas
```

Executar um bytecode previamente compilado:

```sh
./build/basic32 examples/hello.b32
./build/basic32 build/hello.b32
```

Inspecionar o bytecode e mostrar as fases:

```sh
./build/basic32 --dump-bytecode examples/hello.b32
./build/basic32 -v examples/recursion.bas
```

Depurar um programa:

```sh
./build/basic32 --debug examples/debugger.bas
```

Opções principais:

- `-c`, `--compile-only`: compila e grava um arquivo `.b32`.
- `-o FILE.b32`: seleciona o arquivo de saída; requer `-c`.
- `-v`, `--verbose`: mostra fases de compilação/carregamento e execução.
- `--dump-bytecode`: lista as instruções geradas ou carregadas.
- `-g`, `--debug`: inicia o depurador interativo.
- `--version`: mostra a versão.
- `--help`: mostra a ajuda.

## Depurador

Comandos disponíveis:

| Comando | Função |
|---|---|
| `step` / `s` | Executa uma instrução BASIC |
| `next` / `n` | Executa a instrução atual sem entrar em SUB/FUNCTION |
| `finish` / `out` | Continua até retornar do procedimento atual |
| `continue` / `c` | Continua até breakpoint ou término |
| `break LINE` / `b LINE` | Define breakpoint por linha |
| `delete LINE` / `d LINE` | Remove breakpoint |
| `print NAME` / `p NAME` | Inspeciona variável |
| `print ARRAY(INDEX)` | Inspeciona elemento de array |
| `backtrace` / `bt` | Mostra a pilha de chamadas |
| `list` / `l` | Mostra a próxima linha |
| `where` / `w` | Mostra arquivo, linha e coluna atuais |
| `help` / `h` | Ajuda |
| `quit` / `q` | Encerra a sessão de depuração |

O depurador suporta até 64 breakpoints por linha. Em arquivos `.b32`, a
informação de linha e coluna permanece disponível; o trecho do fonte só pode
ser mostrado quando o fonte original também está disponível.

## Recursos da linguagem

O dialeto é próprio, inspirado em GW-BASIC e QuickBASIC. A linguagem possui
inteiros com sinal de 32 bits, valores DOUBLE, strings dinâmicas, arrays
INTEGER/DOUBLE/STRING, tipagem estática com inferência, procedimentos `SUB` e `FUNCTION`, recursão,
tratamento de erros, arquivos, console, vídeo e funções intrínsecas.

Entre os comandos disponíveis estão `PRINT`, `INPUT`, `LINE INPUT`, `IF`,
`FOR/NEXT`, `WHILE/WEND`, `DO/LOOP`, `SELECT CASE`, `GOTO`, `GOSUB`,
`ON ... GOTO`, `ON ... GOSUB`, `DATA`, `READ`, `RESTORE`, `OPEN`, `CLOSE`,
`GET`, `PUT`, `OPTION BASE`, `RANDOMIZE`, `CLS`, `LOCATE`, `COLOR` e
`ON ERROR GOTO`.

Funções intrínsecas incluem `LEN`, `LEFT$`, `RIGHT$`, `MID$`, `INSTR`,
`CHR$`, `ASC`, `STR$`, `VAL`, `SPACE$`, `STRING$`, `UCASE$`, `LCASE$`,
`LTRIM$`, `RTRIM$`, `TRIM$`, `REVERSE$`, `ABS`, `SGN`, `MIN`, `MAX`, `SQR`,
`RND`, `GCD`, `LCM`, `CLAMP`, `ISODD`, `ISEVEN`, `HEX$`, `OCT$`, `BIN$`,
`HEXVAL`, `OCTVAL`, `BINVAL`, `DATE$`, `TIME$`, `TIMER` e `INKEY$`.

## Formato `.b32`

O formato atual é B32C versão 1.5, com cabeçalho de 36 bytes, campos little-
endian explícitos e CRC-32 do payload. O carregador aceita bytecodes versão
1.0 a 1.5; a versão 1.5 acrescenta o opcode `BC_PUSH_F64` e representação
serializada para itens DATA DOUBLE. Cada versão minor acrescenta somente extensões documentadas;
versões antigas não executam arquivos que utilizem recursos de versões
posteriores. Nenhuma estrutura C nativa é gravada diretamente no arquivo.

O formato limita o arquivo a 64 MiB, as instruções a 1.000.000, procedimentos
a 65.535, itens DATA a 1.000.000, parâmetros por procedimento a 4.096 e texto
de instrução a 16 MiB. O carregador verifica versão, flags, limites, opcodes,
referências, CRC, truncamento, campos reservados e bytes extras antes da VM
começar. Consulte `SPEC-BYTECODE-FILE.md`.

## Instalação

```sh
make
sudo make install
```

O prefixo padrão é `/usr/local`; ele pode ser substituído por `PREFIX`, e
`DESTDIR` permite preparar pacotes sem modificar o sistema hospedeiro:

```sh
make install DESTDIR=/tmp/basic32-package PREFIX=/usr
```

Consulte `INSTALL.md` e `SPEC-DISTRIBUTION.md`.

## Organização principal

```text
src/
    compiler/       lexer, parser, semantic, codegen, bytecode_io
    driver/         CLI e pipeline de compilação/execução
    vm/             máquina virtual, pilha e APIs de depuração
    runtime/        arrays, strings e matemática inteira
    debugger/       depurador interativo
    platform/
        memory/     memória
        console/    entrada e saída textual
        video/      cursor, cores e tela
        filesystem/ arquivos
        clock/      relógio e data/hora
        keyboard/   leitura não bloqueante de teclas

tests/              testes unitários e de integração
examples/            programas BASIC-32
    docs/               guias de usuário, porte e depuração
man/                 página de manual
```

## Documentação

- `SPEC-GRAMMAR.md`: gramática da linguagem.
- `SPEC-BYTECODE-FILE.md`: formato binário `.b32`.
- `SPEC-DEBUGGER.md`: depurador.
- `SPEC-DIAGNOSTICS.md`: diagnósticos do compilador e runtime.
- `SPEC-STAGE19.md`: Stage 19.
- `SPEC-STAGE21.md` e `SPEC-FLOATING-POINT.md`: Stage 21 e tipo DOUBLE.
- `RELEASE-NOTES-0.21.0.md`: notas desta etapa.
- `SPEC-MATHINT.md` e `SPEC-INTEGER-CONVERSIONS.md`: novas intrínsecas.
- `SPEC-DISTRIBUTION.md` e `INSTALL.md`: instalação e distribuição.
- `docs/USER-GUIDE.md`: guia do usuário.
- `docs/PORTING.md`: como implementar um backend para outra plataforma.
- `docs/DEBUGGER.md`: referência do depurador.
- `examples/mandel.bas`: Mandelbrot inteiro com linhas numeradas e laços aninhados.
- `examples/floating_point.bas`: literais, cálculos, arrays, funções e DATA/READ DOUBLE.

## Stage 20 — consolidação histórica

O Stage 20 acrescenta a suíte de conformidade de saída exata `.bas`/`.b32`,
fixtures históricos dos formatos B32C 1.3 e 1.4, teste CLI, teste de instalação em
`DESTDIR` e auditoria automatizada da fronteira de plataforma. Consulte
`SPEC-STAGE20.md`, `CONFORMANCE.md`, `PORTABILITY-MATRIX.md` e
`RELEASE-CHECKLIST.md`.

## Stage 21 — ponto flutuante

O Stage 21 mantém `INTEGER` e acrescenta `DOUBLE`. Literais como `2.1` e
`-1.0` podem ser usados em expressões, declarações, arrays, parâmetros,
retornos, `INPUT` e `DATA/READ`. Para validar a implementação, execute
`make clean && make`; o alvo `make test` inclui os testes unitários,
conformidade, auditoria de fronteiras, CLI e instalação em staging.

A promoção para BASIC-32 1.0 permanece condicionada a uma revisão de release
separada: validação na máquina-alvo, revisão de limites e compatibilidade,
política de linguagem congelada e pacote reproduzível. Stage 21 / 0.21.0 não é
ainda a declaração de versão 1.0.

## Stage 21 — ponto flutuante

O Stage 21 mantém `INTEGER` e acrescenta `DOUBLE`. Literais como `2.1` e
`-1.0` podem ser usados em expressões, declarações, arrays, parâmetros,
retornos, `INPUT` e `DATA/READ`. Para validar a implementação, execute
`make clean && make`; o alvo `make test` inclui os testes unitários,
conformidade, auditoria de fronteiras, CLI e instalação em staging.

A promoção para BASIC-32 1.0 permanece condicionada a uma revisão de release
separada: validação na máquina-alvo, revisão de limites e compatibilidade,
política de linguagem congelada e pacote reproduzível. Stage 21 / 0.21.0 não é
ainda a declaração de versão 1.0.

## Stage 21 — ponto flutuante

O Stage 21 mantém `INTEGER` e acrescenta `DOUBLE`. Literais como `2.1` e
`-1.0` podem ser usados em expressões, declarações, arrays, parâmetros,
retornos, `INPUT` e `DATA/READ`. Para validar a implementação, execute
`make clean && make`; o alvo `make test` inclui os testes unitários,
conformidade, auditoria de fronteiras, CLI e instalação em staging.

A promoção para BASIC-32 1.0 permanece condicionada a uma revisão de release
separada: validação na máquina-alvo, revisão de limites e compatibilidade,
política de linguagem congelada e pacote reproduzível. Stage 21 / 0.21.0 não é
ainda a declaração de versão 1.0.

As especificações de etapas anteriores podem preservar o estado histórico
observado quando aquela etapa foi entregue. `SPEC-STATUS.md` identifica os
documentos de referência atuais e as limitações conhecidas.
