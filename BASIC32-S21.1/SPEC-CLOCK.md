# BASIC-32 — contrato do relógio (etapa 16)

## 1. Objetivo e isolamento

O relógio é um subsistema de plataforma independente. O compilador, o runtime e
a VM não chamam diretamente `time()`, `localtime()`, `strftime()`, `clock()` ou
APIs de sistema. A VM recebe um `B32_CLOCK` por `vm_set_clock()`; o driver
seleciona o backend no ponto de composição da aplicação.

Arquivos:

- `src/platform/clock/clock.h`: tipos e interface pública;
- `src/platform/clock/clock.c`: despacho genérico e validação dos callbacks;
- `src/platform/clock/clock_posix.c`: backend de referência para sistemas com
  biblioteca C compatível;
- `tests/platform/test_clock.c`: testes do contrato e dos callbacks.

Um porte pode substituir `clock_posix.c` por `clock_dos.c`, `clock_win32.c`,
`clock_embedded.c` ou outro backend sem alterar compilador, bytecode ou VM.

## 2. Contrato dos callbacks

`B32_CLOCK` fornece quatro callbacks:

- `timer_seconds`: segundos inteiros desde meia-noite local;
- `date_string`: data local no formato `MM-DD-YYYY`;
- `time_string`: hora local no formato `HH:MM:SS` (24 horas);
- `random_seed`: semente não nula para o gerador pseudoaleatório.

Os callbacks de texto recebem buffer e capacidade e devolvem o comprimento sem
contar o NUL final. O despacho valida ponteiros, capacidade, comprimento e
terminação NUL. Resposta inválida ou callback ausente é falha do serviço.

## 3. Funções e comandos BASIC

- `TIMER` ou `TIMER()` retorna INTEGER no intervalo 0..86399. A resolução do
  backend de referência é um segundo.
- `DATE$` ou `DATE$()` retorna STRING no formato `MM-DD-YYYY`.
- `TIME$` ou `TIME$()` retorna STRING no formato `HH:MM:SS`.
- `RANDOMIZE` solicita uma semente ao callback `random_seed`.
- `RANDOMIZE expressão` avalia uma expressão INTEGER e não consulta o relógio.

`DATE$`, `TIME$` e `TIMER` são nomes intrínsecos reservados e somente leitura;
não podem ser usados como variáveis, alvos de `DIM`/`GLOBAL`, SUB ou FUNCTION.

## 4. Backend de referência

`clock_posix.c` usa a biblioteca C para obter o horário local e formatá-lo.
`TIMER` é calculado como `hour * 3600 + minute * 60 + second`. A semente sem
argumento combina o tempo corrente e os ticks de CPU disponíveis no backend,
normalizando zero para um. Não há garantia criptográfica: `RND` é um gerador
pseudoaleatório de uso geral, não um gerador para segurança.

## 5. Erros

A ausência ou falha do relógio gera `VM_ERROR_CLOCK`, que pode ser tratado pelo
`ON ERROR GOTO` conforme as regras gerais de erro. O backend não escreve no
console nem termina o processo.

## 6. Testes

Os testes usam callbacks falsos determinísticos para verificar valores,
comprimentos, falhas, callbacks ausentes e validação de strings malformadas.
Um teste adicional exercita o backend POSIX real sem exigir uma data/hora
específica.
