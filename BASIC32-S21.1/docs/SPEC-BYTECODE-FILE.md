# BASIC-32 — formato de bytecode `.b32` (Etapas 14 a 20)

## 1. Objetivo

O arquivo `.b32` armazena o bytecode gerado pelo compilador BASIC-32 para que
um programa possa ser executado sem carregar ou analisar o fonte `.bas`.
O formato é independente de endianness, alinhamento, tamanho de `long` e layout
de estruturas C.

Nenhuma estrutura C é gravada diretamente. Todos os campos são codificados
explicitamente em little-endian através do subsistema `bytecode_io`.

## 2. Cabeçalho

O cabeçalho tem exatamente 36 bytes:

| Offset | Tamanho | Campo | Valor/regra |
|---:|---:|---|---|
| 0 | 4 | Magic | ASCII `B32C` |
| 4 | 2 | Major | `1` |
| 6 | 2 | Minor | `5` nesta versão |
| 8 | 4 | Header size | `36` |
| 12 | 4 | Flags | `0` |
| 16 | 4 | Instruction count | Quantidade de instruções |
| 20 | 4 | Procedure count | Quantidade de procedimentos |
| 24 | 4 | Main temporary count | Temporários do programa principal |
| 28 | 4 | Payload size | Quantidade de bytes após o cabeçalho |
| 32 | 4 | Payload CRC-32 | CRC-32/ISO-HDLC dos bytes do payload |

Todos os inteiros do cabeçalho são unsigned little-endian. O CRC usa o
polinômio refletido `0xEDB88320`, valor inicial `0xFFFFFFFF` e XOR final
`0xFFFFFFFF`.

## 3. Payload

O payload contém primeiro todas as instruções e depois todos os descritores
de procedimentos. Na versão 1.1, uma seção DATA é acrescentada ao final. A versão 1.2 acrescenta
`BC_RANDOMIZE` e os IDs de intrínsecas DATE$/TIME$/TIMER. A versão 1.3 permite
os IDs de `INKEY$`, `UCASE$`, `LCASE$`, `LTRIM$`, `RTRIM$`, `TRIM$` e
`REVERSE$`; também utiliza o campo `integer` de `BC_DECLARE_ARRAY` para
transportar `OPTION BASE` (0 ou 1). A versão 1.4 amplia os IDs de intrínsecas
para as funções matemáticas inteiras e conversões de base do Stage 19. A versão
1.5 acrescenta `BC_PUSH_F64`, tipos DOUBLE em procedimentos e itens DATA DOUBLE.
Arquivos 1.0 terminam após os descritores de procedimentos e são aceitos como
`data_count = 0`. Arquivos 1.1/1.2 contêm as extensões de suas versões e gravam
zero no campo `BC_DECLARE_ARRAY.integer`.

### 3.1 Instrução

Cada instrução começa com um registro fixo de 32 bytes:

| Ordem | Tamanho | Campo |
|---:|---:|---|
| 1 | 2 | Opcode (unsigned) |
| 2 | 2 | Reservado, deve ser zero |
| 3 | 4 | Integer, signed 32-bit em complemento de dois |
| 4 | 4 | Operand (unsigned) |
| 5 | 4 | Auxiliary (unsigned) |
| 6 | 4 | Text length (unsigned) |
| 7 | 4 | Source line (unsigned) |
| 8 | 4 | Source column (unsigned) |
| 9 | 4 | Statement ID (unsigned) |

Depois do registro fixo vêm exatamente `Text length` bytes de texto, sem
terminador NUL. Texto vazio não acrescenta bytes.

### 3.2 Procedimentos

Cada procedimento é serializado nesta ordem:

1. `name length`: u32.
2. `name`: bytes UTF-8/ASCII conforme os identificadores da linguagem (sem
   terminador NUL; a versão atual restringe identificadores a ASCII).
3. `entry`: u32, índice da instrução de entrada.
4. `parameter count`: u32.
5. `temporary count`: u32.
6. `is function`: u8, somente 0 ou 1.
7. `return type`: u8 (`B32_VALUE_TYPE`).
8. `reserved`: u16, deve ser zero.
9. Para cada parâmetro:
   - `name length`: u32;
   - `name`: bytes sem NUL;
   - `type`: u8 (`B32_VALUE_TYPE`);
   - `is array`: u8, somente 0 ou 1;
   - `reserved`: u16, deve ser zero.

### 3.3 Pool DATA (somente versão 1.1 ou superior)

Após os descritores de procedimentos, o payload contém `data_count` (u32) e
exatamente essa quantidade de registros DATA. Cada registro contém:

1. `type`: u8 (`INTEGER`, `DOUBLE` ou `STRING`).
2. `reserved`: u8, deve ser zero.
3. `reserved`: u16, deve ser zero.
4. `integer`: i32 little-endian em complemento de dois. Para STRING, deve ser zero.
5. `text length`: u32.
6. `text`: exatamente `text length` bytes, sem NUL final.

Para INTEGER, `text length` deve ser zero. Para DOUBLE e STRING, `integer` deve ser zero. Para DOUBLE, `text length` deve ser maior que zero e `text` contém a grafia decimal do literal.
A ordem dos registros é a ordem lexical dos itens DATA no programa-fonte,
inclusive itens declarados dentro de SUB/FUNCTION.

## 4. Limites de segurança

O carregador verifica cabeçalho, versão, flags, comprimentos, CRC, opcodes,
operandos de fluxo de controle, índices de procedimentos, tipos, descritores
de parâmetros e ausência de dados extras.

Limites de segurança atuais (também aplicáveis aos formatos anteriores):

- arquivo completo: 64 MiB;
- instruções: 1.000.000;
- procedimentos: 65.535;
- itens DATA: 1.000.000;
- parâmetros por procedimento: 4.096;
- texto de instrução: 16 MiB;
- identificador/procedimento/parâmetro: 31 bytes.

Arquivos truncados, com CRC incorreto, versão principal desconhecida, flags
reservadas diferentes de zero, campos reservados não nulos, instruções inválidas
ou bytes adicionais após o payload são rejeitados antes da VM começar.

## 5. Compatibilidade

A versão principal muda quando houver quebra incompatível no formato. O carregador 1.5 aceita major 1 e minor 0, 1, 2, 3, 4 ou 5. Para minor 0, não existe seção DATA e o pool é inicializado vazio. Minor 1 acrescenta DATA; minor 2 permite `BC_RANDOMIZE` e DATE$/TIME$/TIMER; minor 3 permite IDs de novas intrínsecas de string/teclado e `BC_DECLARE_ARRAY.integer` igual a 1; minor 4 permite os IDs de `GCD`, `LCM`, `CLAMP`, `ISODD`, `ISEVEN`, `HEX$`, `OCT$`, `BIN$`, `HEXVAL`, `OCTVAL` e `BINVAL`; minor 5 permite `BC_PUSH_F64`, `B32_TYPE_DOUBLE` nos descritores de procedimento e parâmetros, e itens DATA DOUBLE. O opcode `BC_PUSH_F64` armazena sua grafia decimal no campo text da instrução; a VM converte esse texto para `double` na execução. Em arquivos minor inferiores a 3, o campo de base de array deve continuar zero. A compatibilidade é retroativa (runtime novo executa arquivos antigos), não progressiva (runtimes antigos rejeitam arquivos com recursos de minor posterior). Flags e campos reservados permitem extensões futuras sem reinterpretar silenciosamente arquivos antigos.

O formato descreve bytecode BASIC-32, não código de máquina. O arquivo é
portável entre plataformas que implementem a mesma versão da VM e os mesmos
contratos de runtime.

## 6. Extensões da versão 1.5 (Stage 21)

A versão 1.5 mantém o cabeçalho de 36 bytes e o layout-base dos registros.
Acrescenta o opcode `BC_PUSH_F64`, cujo campo `text` contém o literal decimal
original e cujos campos numéricos reservados permanecem zero. O tipo
`B32_TYPE_DOUBLE` passa a ser permitido em tipos de retorno, parâmetros e arrays.
Itens DATA DOUBLE usam `type = B32_TYPE_DOUBLE`, `integer = 0` e texto decimal
não vazio. A validação do carregador rejeita esses recursos em arquivos minor
inferiores a 5. O runtime novo continua executando arquivos 1.0 a 1.4. Runtimes
antigos rejeitam a versão 1.5 por incompatibilidade de versão.

## 7. Interface e isolamento de plataforma

`src/compiler/bytecode_io.h/.c` implementa serialização e validação, usando
somente `B32_FILESYSTEM` para I/O e `memory.h` para alocação. O backend
`fs_stdio.c` fornece os modos `B32_FS_MODE_BINARY_INPUT` e
`B32_FS_MODE_BINARY_OUTPUT`; um porte pode substituí-los sem alterar o formato,
o driver, o compilador ou a VM.

A API pública é:

- `b32_bytecode_save()`;
- `b32_bytecode_load()`;
- `b32_bytecode_destroy()`;
- `b32_bytecode_io_error_string()`.


## 7. Extensões da versão 1.2 (etapa 16)

A versão 1.2 conserva os 36 bytes do cabeçalho e o layout dos registros do
payload. Ela amplia o intervalo permitido de opcode até `BC_RANDOMIZE` e o
intervalo de IDs de `BC_CALL_INTRINSIC` até `B32_INTR_TIMER`. `BC_RANDOMIZE`
aceita operand 0 (semente obtida do relógio) ou 1 (semente INTEGER na pilha);
`auxiliary`, `integer`, `text length` e texto devem ser zero/vazios. Os IDs
DATE$, TIME$ e TIMER exigem zero argumentos. O carregador rejeita esses novos
opcodes/IDs quando o minor do cabeçalho é inferior a 2.


## 8. Extensões da versão 1.3 (etapa 17)

A versão 1.3 mantém o cabeçalho de 36 bytes, o tamanho dos registros de
instrução e a organização do payload. O intervalo de `BC_CALL_INTRINSIC` é
ampliado até `B32_INTR_REVERSE`. `INKEY$` exige zero argumentos; as novas
funções de transformação de strings exigem um argumento STRING.

`BC_DECLARE_ARRAY.integer` passa a carregar o limite inferior (0 ou 1). O valor
é validado no salvamento/carregamento e pela VM. Arquivos minor 0, 1 e 2
precisam manter esse campo zero; o carregador rejeita valor não zero nesses
formatos antigos. O carregador 1.3 aceita bytecodes 1.0, 1.1 e 1.2.


## 9. Extensões da versão 1.4 (etapa 19)

A versão 1.4 conserva o cabeçalho de 36 bytes, os registros de instrução e a
organização do payload. Não introduz opcode novo. O limite superior de
`BC_CALL_INTRINSIC` passa a `B32_INTR_BINVAL` (ID 38). Os IDs acrescentados
são `GCD`/`LCM` (dois argumentos INTEGER), `CLAMP` (três argumentos INTEGER),
`ISODD`/`ISEVEN` (um argumento INTEGER), `HEX$`/`OCT$`/`BIN$` (um argumento
INTEGER) e `HEXVAL`/`OCTVAL`/`BINVAL` (um argumento STRING). O carregador valida
o ID e a aridade de cada intrínseca e rejeita esses IDs quando o minor do
cabeçalho é inferior a 4. O runtime 1.4 continua aceitando bytecodes 1.0 a 1.3.


## 10. Stage 20 (registro histórico)

Stage 20 não alterou o formato persistente naquele momento. O container era
B32C major 1, minor 4, e a etapa acrescentou fixtures e testes de execução
para as versões 1.3 e 1.4; consulte `tests/bytecode/fixtures/` e
`CONFORMANCE.md`. O Stage 21 avançou o formato para minor 5, conforme a seção 6.
