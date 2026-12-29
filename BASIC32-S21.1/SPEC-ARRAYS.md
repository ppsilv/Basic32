# BASIC-32 — Arrays INTEGER, DOUBLE e STRING

## 1. Tipos e declaração

BASIC-32 oferece arrays unidimensionais homogêneos de INTEGER, DOUBLE ou STRING.

```basic
DIM COUNTS(10) AS INTEGER
DIM MEASUREMENTS(10) AS DOUBLE
DIM NAMES$(20) AS STRING
DIM LABELS(5) AS STRING
```

Sem `AS`, o sufixo `$` determina STRING; sem sufixo, o tipo é INTEGER. DOUBLE exige declaração explícita `AS DOUBLE`. Um
símbolo declarado explicitamente com `AS STRING` não precisa terminar em `$`.

## 2. Limites

`DIM A(N)` declara o limite superior inclusivo. A base é zero por padrão:

- sem `OPTION BASE`: índices `0..N` (N+1 elementos);
- `OPTION BASE 0`: índices `0..N`;
- `OPTION BASE 1`: índices `1..N` (N elementos).

`OPTION BASE` é uma configuração única de nível superior e deve preceder a
primeira declaração de array. Somente as bases 0 e 1 são suportadas. Arrays
multidimensionais, limites inferiores/superiores independentes e `REDIM` não
fazem parte da versão 0.20.0.

## 3. Inicialização e acesso

- INTEGER começa em zero.
- DOUBLE começa em 0.0.
- STRING começa vazia.
- Leitura e escrita verificam os limites inferior e superior.
- Acesso fora dos limites gera erro de runtime `VM_ERROR_ARRAY_BOUNDS`.
- A atribuição verifica o tipo do elemento; INTEGER pode ser armazenado em DOUBLE por promoção, mas DOUBLE não pode ser armazenado em INTEGER. Não há conversão número/STRING.

## 4. Escopo e passagem por referência

Arrays podem ser globais ou locais. Cada chamada de SUB/FUNCTION possui seus
próprios arrays locais; chamadas recursivas não compartilham os arrays locais
entre frames. Um parâmetro declarado com parênteses vazios (`ITEMS()`) recebe
uma referência ao array do chamador. Modificações feitas pelo procedimento
alteram o array original. A referência retida é liberada quando o frame termina.

## 5. Runtime e portabilidade

`src/runtime/arrays.h/.c` implementa armazenamento, limites e contagem de
referências usando exclusivamente `memory.h`. O runtime não acessa diretamente
o sistema operacional. `OPTION BASE` é transportado no campo definido da
instrução `BC_DECLARE_ARRAY` e no formato B32C 1.3 ou superior.

## 6. Testes

```sh
make test-arrays
make test-semantic
make test-vm
make test-conformance
```

Os testes cobrem bases 0 e 1, tipos INTEGER/DOUBLE/STRING, limites, passagem por
referência, arrays locais/globais e isolamento de arrays locais em recursão.
