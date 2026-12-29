# BASIC-32 0.20.1 — Correção de linhas numeradas em terminadores de bloco

Esta é uma atualização corretiva da consolidação 0.20.0. O formato de bytecode
continua sendo B32C 1.4; não há alteração na serialização nem nos opcodes.

## Correção

O parser agora reconhece números de linha imediatamente anteriores a
terminadores de blocos, incluindo `NEXT`, `WEND`, `LOOP`, `ELSE`, `CASE` e
`END IF`, quando esses terminadores são encontrados no contexto de um bloco.
O número continua sendo registrado como rótulo BASIC, mas o terminador fica
para o parser do bloco que o abriu.

Isso corrige programas BASIC clássicos como Mandelbrot que usam linhas
numeradas e destinos `GOTO` posicionados no `NEXT` de um laço:

```basic
10 FOR Y = 0 TO 1
20 FOR X = 0 TO 2
30 PRINT X; ","; Y
40 NEXT X
50 NEXT Y
```

## Testes de regressão

- Parser com `NEXT` numerado em laços FOR aninhados.
- Parser com `WEND` e `LOOP` numerados.
- Execução completa de laços numerados aninhados.
- Execução do Mandelbrot de 78 por 24 caracteres.
- Comparação da saída entre `.bas` e `.b32`.

## Compatibilidade

- Versão do produto: 0.20.1.
- Formato de bytecode: B32C 1.4 (inalterado).
- Nenhuma mudança na semântica de INTEGER, overflow ou aritmética.
