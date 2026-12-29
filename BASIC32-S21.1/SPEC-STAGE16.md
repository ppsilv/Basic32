# BASIC-32 — especificação da etapa 16

## 1. ON expressão GOTO / GOSUB

Sintaxe:

```basic
ON expressão GOTO destino1, destino2 [, destino3 ...]
ON expressão GOSUB destino1, destino2 [, destino3 ...]
```

O seletor deve ser INTEGER. A seleção começa em 1: valor 1 escolhe o primeiro
destino, valor 2 o segundo e assim por diante. Zero, valores negativos e
valores maiores que a quantidade de destinos não desviam; a execução continua
na instrução seguinte ao `ON`. `GOTO` transfere o controle sem retorno.
`GOSUB` retorna à instrução seguinte ao `ON` quando o destino executa
`RETURN`. Cada destino precisa resolver para um rótulo no escopo atual do
programa ou procedimento.

## 2. RANDOMIZE

```basic
RANDOMIZE
RANDOMIZE expressãoInteira
```

Com expressão, `RANDOMIZE` define o estado do gerador pseudoaleatório usando
os 31 bits inferiores do valor INTEGER; zero é normalizado para um. Sem
expressão, solicita uma semente ao backend de relógio. `RND` mantém seu
comportamento inteiro e sua sequência determinística para uma semente dada.

## 3. Intrínsecas de relógio

- `TIMER` e `TIMER()` retornam segundos inteiros desde a meia-noite local
  (0..86399).
- `DATE$` e `DATE$()` retornam `MM-DD-YYYY`.
- `TIME$` e `TIME$()` retornam `HH:MM:SS`, usando relógio de 24 horas.

`DATE$`, `TIME$` e `TIMER` são intrínsecas somente para leitura; nomes
reservados não podem ser declarados por `DIM`/`GLOBAL` nem como SUB/FUNCTION.
Não há suporte a ponto flutuante.

## 4. Camada de relógio

`src/platform/clock/clock.h` define os callbacks de TIMER, DATE$, TIME$ e
semente aleatória. `clock.c` realiza o despacho e valida as respostas.
`clock_posix.c` é o backend de referência. Outro sistema pode substituir
apenas esse backend, sem alterar compilador ou VM. Consulte `SPEC-CLOCK.md`.

## 5. Formato de bytecode

O contêiner permanece major 1 e avança para minor 2. O minor 2 acrescenta
`BC_RANDOMIZE` e os IDs das intrínsecas DATE$/TIME$/TIMER; o layout de campos
do payload permanece o mesmo. O runtime novo continua carregando arquivos 1.0
e 1.1, respeitando os limites de opcode/IDs próprios dessas versões. Runtimes
antigos não carregam arquivos que utilizam recursos 1.2.

## 6. Limitações

`TIMER` possui resolução de um segundo no backend de referência. `DATE$` usa
a data local, não UTC. Strings são sequências de bytes. `RANDOMIZE` sem
argumento depende do serviço de relógio ativo. `RND` não é criptográfico.
