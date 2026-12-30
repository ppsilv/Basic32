# BASIC32 - contexto do projeto
Atualizado em 29/12/2026. Base analisada: Versao1.0.zip (VERSION = 1.0.0).

## Como trabalhar
- Responder em português.
- Ler o ZIP mais recente antes de propor mudanças; o código é a referência. Se faltar arquivo, pedir (dizer qual e para quê), não supor.
- Mandar só o trecho alterado, não o arquivo inteiro. Apontar falta de checagem de limites.
- Economizar créditos. Explicar passo a passo o que for de kernel/drivers.

## O que é
Compilador BASIC + máquina virtual própria, bytecode .b32 (B32C 1.5), em ANSI C (C90).
Tipos INTEGER (32 bits), DOUBLE e STRING. Backends incluídos: Linux/POSIX/stdio.

## Estrutura (BASIC32-S21.1/)
- src/compiler/  lexer, parser, semantic, codegen, bytecode_io (.b32)
- src/vm/        vm.c (execução), vm_stack.c
- src/runtime/   strings, arrays, mathint
- src/driver/    main.c (opções de linha de comando), driver.c, version.h
- src/debugger/  debugger.c
- src/platform/  console, video, keyboard, filesystem, clock, memory
  (interface genérica + backend; um porte troca o backend)
- tests/, examples/, SPEC-*.md, Makefile
- SuiteTests/ (fora da pasta do fonte): suítes .bas de validação

## Comandos
    make clean && make          (compila e roda todos os testes)
    make basic32                (só o executável, em build/)
    ./build/basic32 prog.bas
    ./build/basic32 -c -o prog.b32 prog.bas
    -g depurador, -v detalhado, --dump-bytecode

## Limites da linguagem (não tratar como bug sem analisar)
- Sem notação científica em literais (1.25E3).
- DOUBLE precisa de AS DOUBLE; variável implícita é INTEGER.
- Sem conversão automática DOUBLE -> INTEGER. FOR/NEXT só com INTEGER.

## Estado em 29/12/2026
- make limpo, sem warnings; testes passam, também com ASan/UBSan.
- Suítes .bas passam; os testes negativos são rejeitados como esperado.
  06_INPUT_DOUBLE_FORMATOS não foi rodado até o fim (entrada automática insuficiente).
- Revisão linha a linha do código ainda não foi feita.

## Correção proposta: limite de instruções (conferir se já foi aplicada)
Sintoma: "runtime error: instruction step limit exceeded" em laço longo e válido.
Causa: src/vm/vm.c fixa step_limit = 10000000 em vm_init().
Mudança (testada numa cópia: testes passam):
- vm_init():                         vm->step_limit = 0UL;   /* 0 = sem limite */
- vm_run() e vm_debug_execute_one(): if (vm->step_limit != 0UL && vm->steps >= vm->step_limit) {
Ctrl-C interrompe o programa (confirmado pelo autor).

## Observações
- Arrays grandes: dim x(9000000) as integer usa pelo menos 36 MB; não cabe nos 8 MB do Rigel.
- CONTEXTO_PARA_NOVOS_CHATS_STAGE21.md (no ZIP) descreve a 0.21.0 e é anterior ao 1.0.0.

## A completar
- Onde roda hoje: só Linux ou também no Rigel? Arquivos de plataforma do Rigel e Makefile.
- Outros erros a corrigir (programa .bas, saída obtida, saída esperada).

## Suíte de testes e defeitos encontrados (29/12/2026, todos corrigidos por patch)
suite_test.bas: com os 4 patches: 112 ok, 0 falhas. Mesmo resultado via .b32 e com ASan.
1. CORRIGIDO (do_inicio.patch; conferir se já foi aplicado): DO WHILE/UNTIL no início.
   parser.c, semantic.c, codegen.c. Testes 512 e 513 voltaram para suite_test.bas.
2. CORRIGIDO (for_limite.patch, aplicar depois do do_inicio.patch; conferir se já foi aplicado):
   FOR nos limites do INTEGER. compile_for() em codegen.c. No limite, a variável fica com o
   último valor usado (não há valor "um passo além").
3. CORRIGIDO (erro_read.patch): READ além do fim, tipo errado em READ e falha de relógio
   agora são capturados por ON ERROR. vm_error_is_recoverable() em vm.c. Teste 609.
4. CORRIGIDO (erro_double.patch): estouro de DOUBLE dá o erro 35, "DOUBLE overflow or invalid
   result". Novo código no fim do enum em vm.h. Teste 209.
Ordem dos patches: do_inicio, for_limite, erro_read, erro_double.
Pendente: acrescentar o código 35 na SPEC-ERRORS.md.

## Forma de entrega preferida
Correções em arquivo .patch (o autor gostou).
