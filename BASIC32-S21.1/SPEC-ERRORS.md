# BASIC-32 — tratamento de erros em tempo de execução (etapa 11)

Status: **implementado na VM e coberto por testes integrados**.

Esta etapa define o tratamento estruturado de erros recuperáveis em tempo de execução. O recurso é implementado no compilador/VM e não depende de APIs do sistema operacional. Erros originados por console, vídeo e filesystem chegam à VM pelos contratos abstratos correspondentes.

## 1. Sintaxe BASIC

```basic
ON ERROR GOTO TRATA_ERRO
ON ERROR GOTO 0

RESUME
RESUME NEXT
RESUME CONTINUA

PRINT ERR
PRINT ERR$
```

- `ON ERROR GOTO label` instala ou substitui o handler do escopo de chamada atual.
- `ON ERROR GOTO 0` desabilita o handler do escopo atual.
- `RESUME` reexecuta a instrução BASIC completa que falhou.
- `RESUME NEXT` continua na primeira instrução BASIC após a que falhou.
- `RESUME label` continua no rótulo indicado.
- `ERR` contém o código numérico do último erro capturado.
- `ERR$` contém a descrição textual do último erro capturado.

`ERR` e `ERR$` são intrínsecos somente para leitura. A atribuição a qualquer um deles é erro semântico.

## 2. Exemplo

```basic
ON ERROR GOTO TRATA_ERRO

OPEN "DADOS.TXT" FOR INPUT AS #1
LINE INPUT #1, TEXTO$
CLOSE #1
PRINT TEXTO$
END

TRATA_ERRO:
    PRINT "ERRO "; ERR
    PRINT ERR$
    RESUME NEXT
```

Se a abertura ou leitura falhar, o handler imprime o código e a descrição, e `RESUME NEXT` prossegue após a instrução BASIC que falhou.

## 3. Limites de escopo

Um handler pertence à invocação atual do programa principal, SUB ou FUNCTION. Quando um procedimento é chamado, a VM preserva o contexto de erro do chamador. Um `ON ERROR GOTO` executado dentro do procedimento substitui o contexto apenas naquela invocação; ao retornar, o contexto do chamador é restaurado.

Um handler do chamador também pode tratar erros que ocorram dentro de uma função ou subrotina chamada. Nesse caso, a VM suspende temporariamente os frames e os retornos `GOSUB` mais profundos que o escopo do handler. Ao executar `RESUME`, esses contextos são restaurados antes da continuação.

O handler não pode ser chamado recursivamente para tratar um erro ocorrido dentro dele próprio. Um erro no handler encerra a execução com o erro correspondente. Essa regra evita loops de tratamento infinitos e torna o estado de retomada inequívoco.

## 4. Semântica de retomada

O gerador de bytecode delimita cada instrução BASIC com `BC_STATEMENT_BEGIN` e `BC_STATEMENT_END`, associados a um identificador de instrução.

Ao começar uma instrução com handler ativo, a VM guarda uma cópia da pilha de operandos no início da instrução. Se a instrução falhar:

- `RESUME` restaura essa pilha e volta ao início da mesma instrução BASIC;
- `RESUME NEXT` localiza o fim da mesma instrução BASIC e continua depois dele;
- `RESUME label` restaura o contexto de execução compatível e salta para o endereço do rótulo.

Isso é importante porque uma instrução BASIC pode gerar vários opcodes. Retomar simplesmente no opcode seguinte poderia deixar operandos parciais na pilha ou continuar no meio de uma expressão.

O handler deve concluir suas próprias chamadas e deixar o nível de chamadas e o nível `GOSUB` balanceados antes de executar `RESUME`. Uma retomada com contextos incompatíveis produz `VM_ERROR_INVALID_ERROR_HANDLER_STATE`.

A VM restaura pilha de operandos, frames de chamadas e pilha de `GOSUB`; não desfaz efeitos externos que já tenham ocorrido. Por exemplo, bytes já escritos em um arquivo ou texto já enviado ao console não podem ser revertidos. Portanto, usar `RESUME` para repetir uma operação com efeitos externos pode repetir parcialmente esses efeitos.

## 5. Códigos de erro

O valor de `ERR` corresponde ao valor do enum `B32_VM_ERROR` declarado em `src/vm/vm.h`. Os códigos atuais são:

| Código | Identificador | Descrição de `ERR$` |
|---:|---|---|
| 0 | `VM_ERROR_NONE` | no VM error |
| 1 | `VM_ERROR_OUT_OF_MEMORY` | out of memory |
| 2 | `VM_ERROR_STACK_OVERFLOW` | value stack overflow |
| 3 | `VM_ERROR_STACK_UNDERFLOW` | value stack underflow |
| 4 | `VM_ERROR_INTEGER_OVERFLOW` | 32-bit integer overflow |
| 5 | `VM_ERROR_DIVISION_BY_ZERO` | division by zero |
| 6 | `VM_ERROR_INVALID_TYPE` | invalid value type |
| 7 | `VM_ERROR_INVALID_BYTECODE` | invalid bytecode |
| 8 | `VM_ERROR_UNSUPPORTED_OPCODE` | opcode not implemented in this VM stage |
| 9 | `VM_ERROR_CONSOLE` | console operation failed |
| 10 | `VM_ERROR_STEP_LIMIT` | instruction step limit exceeded |
| 11 | `VM_ERROR_NEGATIVE_EXPONENT` | negative exponent is not supported for INTEGER power |
| 12 | `VM_ERROR_CALL_STACK_OVERFLOW` | procedure call stack overflow |
| 13 | `VM_ERROR_RETURN_MISMATCH` | RETURN does not match active call context |
| 14 | `VM_ERROR_ARRAY_BOUNDS` | array index out of bounds |
| 15 | `VM_ERROR_INVALID_ARRAY_BOUND` | invalid array upper bound |
| 16 | `VM_ERROR_NOT_ARRAY` | variable is not a declared array |
| 17 | `VM_ERROR_INPUT_UNAVAILABLE` | console input is not available |
| 18 | `VM_ERROR_INPUT_EOF` | end of input while reading a value |
| 19 | `VM_ERROR_INPUT_FORMAT` | invalid input format |
| 20 | `VM_ERROR_VIDEO` | video operation failed or is unavailable |
| 21 | `VM_ERROR_INVALID_VIDEO_PARAMETER` | invalid video coordinate, color or dimension |
| 22 | `VM_ERROR_FILESYSTEM` | filesystem operation failed |
| 23 | `VM_ERROR_FILE_CHANNEL` | invalid or unopened file channel |
| 24 | `VM_ERROR_FILE_EOF` | unexpected end of file |
| 25 | `VM_ERROR_FILE_FORMAT` | invalid binary file data or filename |
| 26 | `VM_ERROR_INVALID_FILE_POSITION` | file positions are one-based and must be positive |
| 27 | `VM_ERROR_RESUME_WITHOUT_ERROR` | RESUME used without an active error handler |
| 28 | `VM_ERROR_INVALID_ERROR_HANDLER_STATE` | invalid error-handler or RESUME state |

Os valores são parte do contrato atual de runtime; novos códigos devem ser acrescentados ao final do enum para preservar os valores existentes.

## 6. Erros recuperáveis e fatais

Erros de programa e falhas de serviços externos que possuam estado consistente podem ser entregues ao handler, por exemplo overflow, divisão por zero, índices de array inválidos, entrada inválida, falhas de vídeo e de filesystem.

Falhas de integridade da VM não são recuperáveis: falta de memória, bytecode inválido, opcode não suportado, corrupção/underflow da pilha, limite de instruções e inconsistências na pilha de chamadas/retorno. Esses erros encerram a execução mesmo com handler ativo.

`VM_ERROR_RESUME_WITHOUT_ERROR` e `VM_ERROR_INVALID_ERROR_HANDLER_STATE` também não são capturados pelo mesmo handler. Um erro ocorrido enquanto o handler está em execução é fatal para impedir recursão do tratador.

## 7. Implementação

- `src/compiler/parser.c`: reconhece `ON ERROR GOTO 0`, `RESUME`, `RESUME NEXT` e `RESUME label`.
- `src/compiler/semantic.c`: valida os rótulos e torna `ERR`/`ERR$` intrínsecos somente para leitura.
- `src/compiler/codegen.h` e `codegen.c`: emitem os opcodes de handler/retomada, cargas de `ERR` e `ERR$`, e marcadores de fronteira de instrução BASIC.
- `src/vm/vm.h` e `vm.c`: guardam contexto de erro, snapshot da pilha, frames e retornos suspensos; restauram o estado em `RESUME`.
- `tests/vm/test_vm.c`: testes de retomada, handler de procedimento, erro em FUNCTION, falha de filesystem e prevenção de erro recursivo.

## 8. Testes

```sh
make test-vm
make test
```

Os casos integrados verificam `RESUME`, `RESUME NEXT`, `RESUME label`, retry da instrução BASIC completa, handler do chamador capturando erro em FUNCTION, handler local em SUB, `ON ERROR GOTO 0`, falha de filesystem, `ERR`/`ERR$`, atribuição inválida aos intrínsecos e `RESUME` sem erro ativo.


## Nota de implementação 11.1 — inicialização de temporários

A VM inicializa `B32_VALUE` temporários no início de cada despacho de opcode.
Isso garante que `BC_LOAD_ERR_STRING` e outros caminhos que usam
`b32_value_set_*()` comecem de um valor vazio válido; os setters podem liberar
o payload anterior e nunca devem receber estruturas não inicializadas. O teste
`test_error_string_temporary_is_initialized` verifica duas leituras consecutivas
de `ERR$` no mesmo tratador.


## Falhas do serviço de relógio (etapa 16)

A ausência, falha ou resposta inválida dos callbacks do contrato `B32_CLOCK`
é reportada como `VM_ERROR_CLOCK`. Como erro de serviço de runtime, pode ser
encaminhada ao tratador `ON ERROR GOTO`, respeitadas as regras gerais para
erros recuperáveis e para falhas fatais descritas acima.
