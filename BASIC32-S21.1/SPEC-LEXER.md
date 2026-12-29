# BASIC-32 — Especificação do Lexer (etapa 1)

## Responsabilidade

Converter um buffer-fonte BASIC-32 em uma sequência de tokens com localização. O lexer não lê arquivos, não escreve no console, não aloca memória e não depende de APIs do sistema operacional.

## Interface

- `lexer_init(LEXER *, const char *)`: inicializa sobre um buffer existente.
- `lexer_next_token(LEXER *)`: devolve o próximo token.
- `lexer_destroy(LEXER *)`: limpa o estado; não libera o buffer-fonte.
- `lexer_error_string()`: converte um código de erro em mensagem.
- `lexer_token_name()`: converte um tipo de token em nome para testes/diagnóstico.

Cada token contém tipo, ponteiro não proprietário para o texto original, comprimento, offset e linha/coluna de início. Números decimais também contêm sua magnitude em `unsigned long`.

## Tokens

O enum `TOKEN_TYPE` em `src/compiler/lexer.h` é a fonte normativa desta etapa. Palavras compostas são representadas por tokens separados. `COLOR` é palavra-chave de vídeo; `SCREENWIDTH` e `SCREENHEIGHT` são identificadores reconhecidos como funções intrínsecas pela análise semântica. Por exemplo, `END IF` produz `TOK_END`, `TOK_IF`.

## Identificadores

Gramática lexical: `[A-Za-z][A-Za-z0-9_]*[$]?`. O `$` é permitido somente como sufixo final. O comprimento máximo é 31 bytes, incluindo `$`. Palavras-chave são reconhecidas sem distinção de caixa ASCII; identificadores preservam seu texto original.

## Literais numéricos

Inteiros são decimais; o lexer aceita magnitude até `2147483648`, armazenada em `unsigned long`, para permitir que o parser reconheça `-2147483648`. A magnitude adicional é rejeitada em contexto positivo. Números de linha têm limite `2147483647`.

O Stage 21 acrescenta `TOK_FLOAT_LITERAL`. São aceitos formatos decimais com dígitos antes do ponto (`2.1`, `2.`) ou sem parte inteira (`.5`). O sinal é um operador unário separado na maioria das expressões. Notação exponencial (`1.2E3`) não faz parte da gramática atual. O texto original do literal é preservado no token; a conversão e a verificação de faixa são feitas na análise semântica/runtime.

## Literais string

Começam e terminam com `"`. Aspas internas são duplicadas (`""`). O token mantém a grafia original, inclusive delimitadores. Quebra de linha antes do fechamento é erro.

## Comentários e fim de linha

- `REM` é um token de comando e descarta o restante da linha.
- Apóstrofo (`'`) descarta o restante da linha sem gerar token.
- LF, CRLF e CR produzem um token `TOK_EOL`.
- Uma linha final sem terminador físico produz `TOK_EOL` sintético quando contém tokens.

## Números de linha opcionais

Uma sequência decimal no primeiro item não branco de uma linha é `TOK_LINE_NUMBER` quando seguida por espaço horizontal, `:`, fim de linha ou EOF. Nos demais contextos, números decimais são `TOK_INTEGER_LITERAL`.

## Erros

O primeiro erro é armazenado em `LEXER.error`, junto com linha e coluna. O lexer devolve `TOK_ERROR` uma vez e, nas chamadas seguintes, `TOK_EOF`.

Stage 10 adds the reserved word `EOF`, emitted as `TOK_EOF_FUNCTION` when used
as the file-status built-in function name. The parser accepts the call form
`EOF(expression)`.
