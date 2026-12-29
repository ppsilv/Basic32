# BASIC-32 — teclado e INKEY$ (etapa 17)

## 1. Regra de portabilidade

O compilador, a VM e o runtime não chamam diretamente APIs de teclado ou
terminal. O único contrato público é `src/platform/keyboard/keyboard.h`.
O despacho genérico está em `keyboard.c`; o backend POSIX de referência está
em `keyboard_posix.c`. Um porte para DOS, Windows, terminal próprio ou sistema
embarcado substitui o backend, sem alterar a VM.

## 2. Contrato C

`B32_KEYBOARD` contém um contexto opaco e um callback `poll_key`.

- retorno `1`: uma tecla foi recebida; `*key` contém um byte (0..255);
- retorno `0`: nenhuma tecla está disponível neste instante;
- retorno `-1`: falha no backend.

O contrato é não bloqueante. O callback não deve esperar que o usuário
pressione uma tecla.

## 3. INKEY$

`INKEY$` e `INKEY$()` são aceitos como expressões sem argumentos.

- uma tecla disponível retorna uma STRING de exatamente um byte;
- nenhuma tecla disponível retorna STRING vazia;
- falha do backend gera `VM_ERROR_KEYBOARD`, que pode ser tratado pelo
  mecanismo `ON ERROR` existente.

A função é somente leitura e seu nome é reservado. A string representa bytes,
não caracteres Unicode; sequências especiais de teclado podem chegar em várias
chamadas, conforme o backend.

## 4. Backend POSIX

`keyboard_posix.c` concentra `select`, `read`, `isatty` e `termios`. Em um
terminal, desativa temporariamente o modo canônico e o eco durante a consulta,
e restaura as configurações originais antes de retornar. Em stdin que não seja
TTY, apenas consulta disponibilidade e lê no máximo um byte.

O backend não guarda estado de teclado entre chamadas. Uma implementação para
outra plataforma deve respeitar os mesmos retornos e não bloquear.

## 5. Testes

`tests/platform/test_keyboard.c` testa despacho, ausência de callback, retorno
sem tecla, tecla disponível, erro e inicialização POSIX. A VM usa um teclado
falso para verificar `INKEY$`, `INKEY$()`, string vazia e propagação de erro.
