# BASIC-32 — SELECT CASE completo (etapa 17)

## 1. Sintaxe

```basic
SELECT CASE EXPRESSAO
    CASE 1, 2, 3
        PRINT "EXATO"
    CASE 10 TO 20
        PRINT "INTERVALO"
    CASE IS >= 100
        PRINT "COMPARADOR"
    CASE ELSE
        PRINT "OUTRO"
END SELECT
```

Um `CASE` pode conter uma lista separada por vírgulas. Cada item é um valor
exato, um intervalo `expressao TO expressao` ou um comparador `IS` seguido de
um operador relacional e uma expressão. Os operadores relacionais aceitos após
`IS` são `=`, `<>`, `<`, `>`, `<=` e `>=`.

## 2. Semântica

- A expressão seletora é avaliada exatamente uma vez.
- Cada item de `CASE` é avaliado na ordem em que aparece.
- Um `CASE` é selecionado se qualquer um de seus itens corresponder.
- Intervalos incluem ambos os limites: `CASE 3 TO 8` aceita 3 e 8.
- Se o limite inferior de um intervalo for maior que o superior, o intervalo
  simplesmente não corresponde a nenhum valor.
- A comparação usa a semântica relacional do tipo; INTEGER compara números e
  STRING compara sequências de bytes.
- Todos os valores/limites devem ter o mesmo tipo da expressão seletora.
- `CASE ELSE` é opcional, pode aparecer uma vez e precisa ser o último caso.
- Após executar o bloco do caso selecionado, o fluxo salta para depois de
  `END SELECT`; nenhum caso posterior é executado.

## 3. Implementação

O parser cria nós AST distintos para valores exatos, intervalos e comparadores.
A análise semântica verifica tipos e a posição de `CASE ELSE`. O codegen salva
a expressão seletora em um temporário, evitando reavaliar expressões com
efeitos colaterais, e emite comparações e saltos condicionais para cada caso.
