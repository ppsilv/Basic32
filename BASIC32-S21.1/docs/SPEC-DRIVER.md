# BASIC-32 — especificação do executável e driver (Etapas 13–20)

## 1. Objetivo

O executável `basic32` compila fontes `.bas`, grava bytecode portátil `.b32` e
carrega arquivos `.b32` para execução sem recompilação.

## 2. Linha de comando

```text
basic32 [options] program.bas
basic32 [options] program.b32
```

Opções:

- `-c`, `--compile-only`: compila fonte e grava bytecode. Por padrão, troca a
  extensão `.bas` por `.b32`; se a fonte não terminar em `.bas`, acrescenta
  `.b32` ao nome.
- `-o FILE.b32`: escolhe o destino `.b32`; requer `-c` e a extensão `.b32`.
- `-v`, `--verbose`: mostra fases do pipeline/carregamento e passos de execução.
- `--dump-bytecode`: lista o bytecode gerado ou carregado.
- `-h`, `--help`: mostra ajuda.
- `--version`: mostra a versão do driver.

Um arquivo com extensão `.b32` (case-insensitive) é tratado como bytecode. O
carregador também valida o magic, a versão e a integridade antes de executar.
Somente um arquivo de entrada é aceito por invocação.

## 3. Pipeline de fonte

1. Abre e lê o fonte pela interface `B32_FILESYSTEM`.
2. Executa lexer/parser e constrói a AST.
3. Faz análise semântica.
4. Gera `B32_BYTECODE` em memória.
5. Opcionalmente lista o bytecode.
6. Em `-c`, serializa o bytecode com `b32_bytecode_save()` e encerra sem VM.
7. Sem `-c`, inicializa os backends e executa a VM.
8. Libera VM, bytecode, AST, tabelas semânticas e fonte.

## 4. Pipeline de bytecode

1. Abre o arquivo por `B32_FS_MODE_BINARY_INPUT`.
2. Lê e valida o cabeçalho `B32C` e a versão do formato.
3. Verifica tamanhos e limites antes de alocar payloads.
4. Lê o payload, verifica CRC-32 e rejeita bytes extras.
5. Desserializa instruções e procedimentos campo a campo.
6. Valida opcodes, tipos, destinos de salto e referências a procedimentos.
7. Inicializa a VM com o bytecode carregado.
8. Destrói bytecode e recursos ao terminar.

Veja `SPEC-BYTECODE-FILE.md` para o formato exato.

## 5. Códigos de saída

- `0`: compilação/gravação ou execução concluída.
- `1`: erro de arquivo, formato, carregamento ou configuração.
- `2`: uso incorreto da CLI ou erro de compilação.
- `3`: erro não recuperado durante a execução da VM.

## 6. Isolamento de plataforma

`driver.c` e `bytecode_io.c` não usam `fopen`, `fread`, `fwrite`, `stdin`,
`stdout` ou APIs específicas de sistema operacional. Todo I/O de fonte e
bytecode passa por `fs.h`; console e vídeo passam pelas respectivas interfaces;
alocação passa por `memory.h`.

O backend stdio implementa os modos binários usando `rb` e `w+b`. Um porte pode
substituir o backend filesystem sem modificar o formato `.b32`, driver,
compilador ou VM.


## 6. Relógio do host (etapa 16)

`main.c` seleciona `b32_clock_init_posix()` e passa o contrato ao driver. O
driver instala-o na VM com `vm_set_clock()` tanto para fonte compilado/execução
imediata quanto para bytecode carregado. Portes substituem `clock_posix.c`;
`driver.c`, `main.c` e a VM não devem incorporar APIs específicas de data/hora
fora da seleção do backend hospedeiro.


## 9. Teclado (etapa 17)

O driver instala o backend POSIX por padrão e passa o contrato `B32_KEYBOARD`
para a VM. Testes e outros hospedeiros podem fornecer callback simulado ou
backend alternativo. `INKEY$` não bloqueia e não adiciona dependência de
plataforma ao pipeline de compilação.


## Stage 18 debugger option

`-g` and `--debug` start the interactive debugger for source and bytecode programs. Debugging cannot be combined with `-c`/`--compile-only`. The debugger requires a console backend with `read_char`.


## Stage 19 — advanced debugger and distribution

The debugger adds `next` (step over), `finish` (step out), `backtrace` and
`print ARRAY(INDEX)`. The CLI version is `BASIC-32 0.21.0`. The Makefile
provides `install` and `uninstall`; installation supports `PREFIX`, individual
directory overrides and `DESTDIR` staging. See `SPEC-DISTRIBUTION.md` and
`INSTALL.md`.


## Stage 20 — conformance and CLI smoke tests

The product version is `0.21.0`. The test suite executes representative
programs through the public driver API from source and from serialized `.b32`
files, and the CLI smoke suite checks help, version, source execution,
compile-only, bytecode execution and dumps. The `.b32` container is B32C 1.5; the loader retains compatibility with 1.0–1.4.
