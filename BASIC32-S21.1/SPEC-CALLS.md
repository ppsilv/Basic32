# BASIC-32 — SUB, FUNCTION e frames de chamada (etapa 6)


> **Nota de status (Stage 20):** este documento é um snapshot da etapa 6. As
> limitações listadas nas seções 8 e 9 foram superadas por etapas posteriores,
> incluindo arrays, I/O, filesystem, bytecode persistente e tratamento de erros.
> Consulte `SPEC-VM.md` e `SPEC-ARRAYS.md` para o estado atual; a referência de
> limites configuráveis também está em `SPEC-OPTION-BASE.md`.


Status: **implementado e testado no núcleo da VM**.

## 1. Objetivo

A etapa 6 acrescenta chamadas de `SUB` e `FUNCTION`, parâmetros escalares por valor, variáveis locais, temporários locais e recursão. O mecanismo funciona com o bytecode produzido pelo lexer, parser, analisador semântico e codegen existentes.

## 2. Frame de chamada

Cada chamada cria um `B32_VM_CALL_FRAME` independente, contendo:

- índice do procedimento;
- endereço de retorno;
- profundidade-base da pilha de operandos;
- tabela de variáveis locais;
- vetor de temporários do procedimento;
- indicação se o procedimento é FUNCTION.

A VM mantém uma pilha dinâmica de frames. A profundidade máxima padrão é 1024 chamadas. Ultrapassar esse limite gera `VM_ERROR_CALL_STACK_OVERFLOW`.

## 3. Parâmetros

Os argumentos são avaliados pelo chamador da esquerda para a direita, empilhados e transferidos para o frame na ordem declarada. Cada parâmetro escalar é copiado para a variável local correspondente.

- INTEGER é passado por valor.
- STRING é passado por valor lógico, com cópia independente pelo sistema de valores existente.
- Arrays ainda não são aceitos pelo executor nesta etapa; parâmetros declarados como array produzem `VM_ERROR_UNSUPPORTED_OPCODE`. A passagem de arrays por referência fica para a etapa de arrays.

A VM verifica em execução a quantidade e os tipos dos argumentos contra os metadados do procedimento armazenados no bytecode.

## 4. Variáveis locais e globais

`BC_DECLARE_SCALAR`, `BC_LOAD_VARIABLE` e `BC_STORE_VARIABLE` agora aceitam `B32_STORAGE_LOCAL` e `B32_STORAGE_GLOBAL`.

- Variáveis locais vivem no frame atual e são destruídas ao retornar.
- Cada chamada recursiva possui tabela de locais própria.
- `GLOBAL` continua acessando a tabela global da VM.
- Uma variável local ainda não criada é inicializada sob demanda: INTEGER começa em zero e STRING começa vazia, conforme o sufixo `$`.
- Acesso a variáveis globais implícitas segue a mesma inicialização padrão.

## 5. Temporários

`LOAD_TEMPORARY` e `STORE_TEMPORARY` selecionam o vetor do frame atual quando a execução está dentro de um SUB/FUNCTION. No programa principal, continuam usando `main_temporary_count`.

Cada invocação recursiva recebe seu próprio vetor, evitando que laços FOR de uma chamada sobrescrevam os temporários de outra chamada.

## 6. Retorno

- `CALL_SUB` cria um frame sem resultado.
- `CALL_FUNCTION` cria um frame cujo retorno deve corresponder ao tipo indicado nos metadados do procedimento.
- `RETURN_SUB` encerra um SUB.
- `RETURN_FUNCTION` consome o resultado da pilha e o devolve ao chamador.
- `RETURN_CONTEXT` primeiro retorna do GOSUB mais recente no mesmo nível de chamada; sem GOSUB pendente naquele nível, retorna do SUB/FUNCTION atual. Para FUNCTION, usa o valor da variável de retorno com o nome da função.

A VM verifica se a pilha de operandos voltou à profundidade existente na entrada do procedimento. Desequilíbrios geram `VM_ERROR_RETURN_MISMATCH`.

A pilha de GOSUB armazena também a profundidade de chamada, impedindo que um RETURN dentro de uma função consuma acidentalmente o endereço de retorno de um GOSUB do chamador.

## 7. Compatibilidade com C89 e portabilidade

O núcleo continua em ANSI C89. A VM não chama serviços de sistema operacional. A alocação passa por `memory.h`; a saída de console continua sendo feita pelo contrato `console.h`.

## 8. Limitações desta etapa

Ainda não estão implementados nesta etapa:

- parâmetros de array por referência;
- criação, leitura e escrita de arrays na VM;
- INPUT / LINE INPUT;
- vídeo e arquivos;
- tratamento estruturado de erros BASIC (`ON ERROR` / `RESUME`);
- serialização do bytecode.

Esses recursos permanecem planejados para etapas próprias, sem serem tratados como suportados.

## 9. Testes

A suíte integrada da VM inclui testes de:

- FUNCTION com parâmetros INTEGER;
- fatorial recursivo;
- SUB com passagem por valor;
- isolamento de variáveis locais;
- chamadas de funções aninhadas;
- GOSUB dentro de SUB e separação dos níveis de retorno;
- FUNCTION STRING e cópia de parâmetros STRING;
- temporários FOR independentes em chamadas recursivas;
- limite de profundidade da pilha de chamadas.

Executar com:

```sh
make test-vm
make test
```
