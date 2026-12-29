# BASIC-32 — DATA, READ e RESTORE (Etapa 15)

## 1. Objetivo

`DATA`, `READ` e `RESTORE` fornecem uma sequência estática de constantes para
programas BASIC. Os valores são coletados durante a compilação, gravados no
bytecode `.b32` e consumidos pela VM em tempo de execução.

## 2. Sintaxe

```basic
DATA 10, -20, 30
DATA "MARIA", "SILVA"
READ A, B, NOME$, SOBRENOME$
RESTORE
RESTORE INICIO
```

Um item DATA é um literal INTEGER, DOUBLE ou STRING. Valores INTEGER devem estar no
intervalo signed de 32 bits. Literais DOUBLE seguem a sintaxe decimal de Stage 21. Strings seguem a regra de aspas duplicadas do
BASIC: `DATA "A""B"` representa os bytes `A"B`.

## 3. Pool e ordem dos dados

O compilador percorre a AST em ordem lexical do arquivo-fonte e constrói um
único pool DATA. A ordem não depende do fluxo de execução. Itens dentro de
`IF`, laços, `SUB` ou `FUNCTION` também pertencem ao pool, mesmo que o bloco
ou procedimento nunca seja executado.

Exemplo:

```basic
DATA 1
SUB ADD_MORE
    DATA 2
END SUB
DATA 3
READ A, B, C
```

`A`, `B` e `C` recebem 1, 2 e 3, respectivamente. `DATA` não gera instruções
executáveis; seus itens são armazenados na seção DATA do bytecode.

## 4. READ

`READ` consome o próximo item DATA para cada destino, na ordem em que os
alvos aparecem. Os tipos devem corresponder de acordo com as regras de promoção:

- INTEGER DATA exige destino INTEGER ou DOUBLE (promoção para DOUBLE).
- DOUBLE DATA exige destino DOUBLE.
- STRING DATA exige destino STRING.
- Não há conversão DOUBLE para INTEGER nem conversão entre números e STRING.

O tipo do destino é o tipo resolvido pela análise semântica. Portanto, são
válidas tanto variáveis com sufixo quanto declarações explícitas:

```basic
READ NAME$
DIM TITLE AS STRING
READ TITLE
```

Arrays tipados também são destinos válidos:

```basic
DIM VALUES(2) AS INTEGER
READ VALUES(0), VALUES(1), VALUES(2)
```

Se não houver item suficiente, ocorre `VM_ERROR_OUT_OF_DATA`. Se o tipo do
item não corresponder ao destino, ocorre `VM_ERROR_DATA_TYPE`. O cursor só
avança quando a leitura e a colocação do valor na pilha são bem-sucedidas.
Ambos os erros podem ser tratados por `ON ERROR GOTO`.

## 5. RESTORE

- `RESTORE` reposiciona o cursor no primeiro item DATA (índice zero).
- `RESTORE label` reposiciona o cursor no índice registrado na posição do
  rótulo.
- Rótulos simbólicos e numéricos são aceitos.
- O rótulo é resolvido no escopo correspondente: programa principal ou
  procedimento que contém o `RESTORE`.
- Um rótulo colocado imediatamente antes de um `DATA` aponta para o primeiro
  item dessa declaração.
- Um rótulo que não esteja associado a uma posição reconhecida pelo codegen
  é erro semântico/de geração, nunca um índice calculado em tempo de execução.

O cursor DATA é global à execução da VM. Um RESTORE dentro de um procedimento
reposiciona esse mesmo cursor global.

## 6. Bytecode e persistência

O codegen emite `BC_READ_DATA`, cujo `operand` contém o tipo esperado, e
`BC_RESTORE_DATA`, cujo `operand` contém o índice de destino no pool. O índice
zero representa `RESTORE` sem rótulo.

Os dados são gravados no final do payload `.b32`. A versão 1.1 introduziu a
seção DATA; a versão 1.5 acrescenta itens DOUBLE. Cada item possui tipo, bytes
reservados, campo INTEGER de 32 bits, comprimento de texto e bytes de texto.
Para DOUBLE, o campo INTEGER é zero e o texto guarda a grafia decimal validada. A versão 1.0 não possuía seção DATA; o carregador atual aceita esses
arquivos antigos e inicializa o pool vazio.

Consulte também `SPEC-CODEGEN.md`, `SPEC-VM.md` e `SPEC-BYTECODE-FILE.md`.

## 7. Limites

- Máximo de 1.000.000 itens DATA por bytecode.
- Valores INTEGER limitados a signed 32 bits.
- DOUBLE validado na análise semântica e representado pelo tipo C `double` na VM.
- Strings sujeitas ao limite de texto e ao limite total de 64 MiB do `.b32`.
- Não há `RESTORE` por índice arbitrário; o destino é o início ou um rótulo.
