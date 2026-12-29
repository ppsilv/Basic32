# BASIC-32 — O que falta para declarar a versão 1.0

## Resultado desta bateria complementar

A bateria foi executada no ambiente Linux x86-64 de preparação usando o
executável BASIC-32 0.21.0:

- 9 grupos locais: 9 aprovados, 0 falhas.
- 13 verificações de bytecode/regressão: 13 aprovadas, 0 falhas.
- Os dois testes negativos foram rejeitados pelo compilador, como esperado.
- `fibo.bas`, `mandel.bas` e `floating_point.bas` tiveram saída idêntica
  executados diretamente como `.bas` e depois de compilados/carregados como
  `.b32`.
- Bytecodes históricos B32C 1.0, 1.1, 1.2, 1.3 e 1.4 foram carregados.

Esse resultado valida os testes no ambiente de preparação; ainda não substitui
a execução no MegaPC do projeto.

## Verificações que ainda precisam ser feitas no MegaPC

1. Executar `./run_release_checks.sh` nesta pasta usando o `basic32` instalado.
2. Na raiz do código-fonte do BASIC-32, executar `make clean && make` e guardar
   a saída completa. O alvo `make` executa a suíte integrada do projeto,
   incluindo testes unitários, integração, conformidade, CLI e instalação
   temporária conforme o Makefile desta versão.
3. Confirmar que `basic32 --version` informa `BASIC-32 0.21.0`.
4. Executar/rever os exemplos interativos que dependem de teclado, entrada ou
   vídeo no terminal/ambiente real, sem tratá-los como testes automatizados.
5. Decidir o escopo da versão 1.0. O pacote atual fornece backend Linux de
   referência; Windows, DOS e sistemas embarcados não devem ser anunciados como
   plataformas suportadas sem backends e validação próprios.
6. Depois desses resultados, congelar a especificação da linguagem e do
   bytecode, gerar a distribuição final e registrar seus checksums.

## Critério para a decisão

Promover para 1.0 somente se os itens aplicáveis acima forem aprovados e não
restarem defeitos bloqueadores. Um teste negativo aprovado é aquele em que o
compilador/runtime rejeita precisamente a operação inválida; não é um defeito.
