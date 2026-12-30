# BASIC-32 — entrada pelo console (Etapa 8; extensão DOUBLE no Stage 21)


> **Nota de status (Stage 20):** este documento registra a entrada por console
> implementada na etapa 8. A observação histórica sobre ausência de tratamento
> `ON ERROR` foi superada na etapa 11; consulte `SPEC-ERRORS.md`. Entrada por
> arquivo permanece especificada em `SPEC-FILESYSTEM.md`.


Esta especificação descreve a entrada de texto pela interface abstrata de console. O contrato é independente do sistema operacional: `vm.c` consome `B32_CONSOLE.read_char`; somente o backend de console conhece a origem real dos bytes.

## 1. Comandos

```basic
INPUT A
INPUT "Digite sua idade: "; IDADE
INPUT A, B, NOME$
LINE INPUT TEXTO$
LINE INPUT "Digite uma frase: "; FRASE$
```

`INPUT` lê campos separados por vírgula. Todos os alvos de uma mesma instrução `INPUT` consomem campos de uma mesma linha física sempre que houver campos suficientes. Se a linha tiver menos campos que alvos, o próximo alvo solicita outra linha.

`LINE INPUT` lê a linha inteira para uma variável STRING. Vírgulas, aspas e espaços fazem parte do conteúdo; não há divisão em campos nem remoção de espaços nas extremidades.

## 2. Prompt

- Um prompt literal é apresentado sem as aspas que delimitam o literal no BASIC.
- Sem prompt, `INPUT` escreve `? ` antes da leitura.
- Sem prompt, `LINE INPUT` não escreve marcador.
- `LINE INPUT` com prompt apresenta o texto literal e começa a leitura imediatamente, sem acrescentar `? `.

Aspas duplicadas no literal de prompt são decodificadas como uma aspa, segundo as regras normais de strings BASIC.

## 3. Campos de INPUT

Campos não citados terminam na próxima vírgula ou no fim da linha. Espaços e tabulações no início e no fim do campo são removidos.

Campos STRING podem ser citados com aspas duplas. Dentro de um campo citado, `""` representa uma aspa literal; vírgulas dentro das aspas não separam campos.

Exemplo de entrada:

```text
10, 20, "DOE, JANE", "He said ""hello"""
```

Para alvos `A, B, NAME$, QUOTE$`, os valores serão `10`, `20`, `DOE, JANE` e `He said "hello"`.

Campos STRING não citados também são aceitos. Campos vazios são aceitos para STRING e produzem `""`; um campo vazio não é um INTEGER válido.

## 4. Campos numéricos

INTEGER:
- Aceita sinal opcional `+` ou `-` seguido por um ou mais dígitos decimais.
- Não aceita ponto decimal nem caracteres extras.
- O intervalo aceito é -2147483648 a 2147483647.

DOUBLE (Stage 21):
- Aceita a sintaxe decimal, com ponto opcionalmente sem dígitos de um dos lados, desde que exista ao menos um dígito.
- Usa conversão e validação por `strtod`; campos fora da faixa ou inválidos são rejeitados.

Espaços e tabulações exteriores são ignorados. Entrada inválida ou fora do intervalo gera `VM_ERROR_INPUT_FORMAT`. Não há conversão automática entre STRING e tipos numéricos, nem de DOUBLE para INTEGER.

## 5. Finais de linha e tamanho

O backend entrega bytes individuais. A VM reconhece LF, CR e CRLF como terminadores de linha e remove somente o terminador. O buffer cresce dinamicamente; não há limite fixo de linha definido pela linguagem, além dos limites de memória e de `unsigned long` da implementação.

EOF antes de qualquer byte de uma nova linha gera `VM_ERROR_INPUT_EOF`. EOF depois de alguns bytes encerra a última linha e permite processá-la. Falha de leitura do backend gera `VM_ERROR_CONSOLE`.

## 6. Erros

- `VM_ERROR_INPUT_UNAVAILABLE`: o backend não forneceu callback de leitura.
- `VM_ERROR_INPUT_EOF`: EOF antes de obter uma linha.
- `VM_ERROR_INPUT_FORMAT`: campo incompatível com o tipo esperado ou INTEGER fora do intervalo.
- `VM_ERROR_CONSOLE`: falha reportada pelo backend.
- `VM_ERROR_OUT_OF_MEMORY`: falha ao ampliar o buffer dinâmico ou criar o valor STRING.

Nesta etapa, entrada inválida encerra a execução com erro de runtime. Não há ainda repetição automática do prompt nem `ON ERROR` operacional; o tratamento geral de erros permanece para uma etapa futura.

## 7. Entrada por arquivo (Etapa 10)

`INPUT #` e `LINE INPUT #` são implementados pela camada filesystem, não pelo
console. Os canais de arquivo usam o mesmo parser de campos e as mesmas regras
de INTEGER/DOUBLE/STRING descritas acima, mas leem por `B32_FILESYSTEM`. Consulte
`SPEC-FILESYSTEM.md` para modos OPEN, canais, EOF, CR/LF/CRLF e erros de arquivo.

## 8. Contrato abstrato de console

`B32_CONSOLE_READ_CHAR_FN` retorna:

- `0` a `255`: byte lido;
- `-1`: fim de entrada;
- `-2`: erro de entrada.

`console.c` faz apenas o despacho genérico de callbacks. `console_stdio.c` é o backend de referência, que usa `fgetc(stdin)`. Um backend DOS, Win32, POSIX alternativo ou embarcado poderá substituir esse arquivo sem alterar a VM.

A estrutura `B32_CONSOLE` deve ser inicializada integralmente. Para o backend padrão, usar `b32_console_init_stdio()`. Consoles de teste devem preencher explicitamente `context`, `write`, `newline`, `tab` e `read_char`; um console somente de saída deve definir `read_char` como ponteiro nulo.

## 9. Testes

```sh
make test-console
make test-vm
make test
```

Os testes de integração usam um console falso em memória. Eles cobrem prompt, valores múltiplos na mesma linha, strings citadas com vírgulas, aspas duplicadas, `LINE INPUT`, CRLF, linhas longas, entrada em elemento de array, limites INTEGER, parsing DOUBLE, formato inválido, EOF e ausência de backend de entrada.
