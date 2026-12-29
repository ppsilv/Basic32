# BASIC-32 — OPTION BASE (etapa 17)

## 1. Sintaxe

```basic
OPTION BASE 0
OPTION BASE 1
```

O valor só pode ser 0 ou 1. A instrução deve aparecer no bloco principal, fora
de IF/laços/SELECT/SUB/FUNCTION, no máximo uma vez e antes da primeira
instrução `DIM` que declare um array.

## 2. Semântica

- Sem `OPTION BASE`, os arrays usam base 0.
- `OPTION BASE 0` declara explicitamente o comportamento padrão.
- `OPTION BASE 1` faz os arrays declarados no programa usarem índices de 1
  até N, inclusive.
- O limite passado em `DIM A(N)` continua sendo o limite superior inclusivo;
  com base 1, a quantidade de elementos é N, não N+1.
- A regra vale para arrays INTEGER e STRING, globais e locais, inclusive os
  arrays locais criados em chamadas recursivas.
- Arrays recebidos por parâmetro preservam os limites do array original.

## 3. Runtime

`B32_ARRAY` mantém `lower_bound`, `upper_bound` e `count`. O runtime calcula o
offset físico como `index - lower_bound` e verifica ambos os limites antes de
acessar o elemento.

`BC_DECLARE_ARRAY.integer` transporta a base (0 ou 1). Os bytecodes `.b32`
versão 1.0, 1.1 e 1.2 possuem esse campo igual a zero e continuam válidos.
A versão 1.3 permite valor 1 e o carregador rejeita base não nula em arquivos
anteriores.
