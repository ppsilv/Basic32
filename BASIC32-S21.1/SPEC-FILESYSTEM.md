# BASIC-32 — Filesystem Specification 1.0

## 1. Architecture rule

All operating-system and native filesystem access is isolated behind
`src/platform/filesystem/fs.h`. The generic dispatcher is `fs.c`; the reference
backend is `fs_stdio.c`. The lexer, parser, semantic analyzer, code generator,
and VM must not call `fopen`, `fread`, `fwrite`, `fseek`, `ftell`, `remove`, or
platform filesystem APIs directly.

A new platform port supplies a backend implementing the callbacks declared in
`fs.h`. The VM only sees `B32_FILESYSTEM`.

## 2. Channels

BASIC-32 provides 16 simultaneous file channels, numbered `#1` through `#16`.
A channel must be opened before use and must be closed before it is reused.
`CLOSE` without a channel closes every open channel. VM destruction also closes
any channel left open by the BASIC program.

## 3. OPEN modes

```basic
OPEN "INPUT.TXT" FOR INPUT AS #1
OPEN "OUTPUT.TXT" FOR OUTPUT AS #2
OPEN "LOG.TXT" FOR APPEND AS #3
OPEN "RECORDS.BIN" FOR BINARY AS #4
```

| Mode | Behavior |
|---|---|
| INPUT | Opens an existing text file for reading. |
| OUTPUT | Creates or truncates a text file for writing. |
| APPEND | Creates a text file if needed and writes at its end. |
| BINARY | Opens or creates a binary file for reading and writing. |

The stdio backend uses text modes for INPUT, OUTPUT and APPEND, allowing the C
runtime to perform native text newline translation. BINARY uses `r+b`, falling
back to `w+b` when the file does not yet exist.

## 4. Text output

```basic
PRINT #1, "TOTAL = "; TOTAL
PRINT #1, A, B
PRINT #1
```

The comma separator writes a tab. The semicolon suppresses a separator. An
item without a trailing separator ends the record with a newline. `PRINT #1`
with no expressions writes a newline.

## 5. Text input

```basic
INPUT #1, A, B, NAME$
LINE INPUT #1, DESCRIPTION$
```

`INPUT #` reads one physical line and parses comma-separated fields. String
fields may be quoted; doubled quotes inside a quoted field represent one quote.
Unquoted string fields are trimmed at their ends. Integer fields accept an
optional sign and decimal digits only. A field/type mismatch, malformed quote,
or out-of-range integer raises a runtime error.

`LINE INPUT #` reads an entire physical line into a STRING and preserves spaces
and commas. LF, CR and CRLF line endings are recognized. A final non-empty line
without a newline is returned once; the next read reports end-of-file.

## 6. EOF

`EOF(channel)` returns `-1` when the current readable position is at end-of-file
and `0` otherwise. It accepts INPUT and BINARY channels. EOF testing does not
consume the next data byte. CRLF handling treats the LF following a consumed CR
as part of the same logical newline.

## 7. Binary format

`GET` and `PUT` require a BINARY channel. Positions are byte positions starting
at 1; position 1 addresses the first byte. Position 0 or a negative position is
an error.

```basic
OPEN "DATA.BIN" FOR BINARY AS #1
PUT #1, 1, TOTAL
PUT #1, 5, NAME$
GET #1, 1, TOTAL
GET #1, 5, NAME$
CLOSE #1
```

The byte representation is independent of host endianness:

* INTEGER: exactly four bytes, signed 32-bit two's-complement, little-endian.
* STRING: a four-byte unsigned length prefix, little-endian, followed by that
  many string bytes. Empty strings have a zero length prefix.

The runtime currently limits a single binary STRING record to 16 MiB to prevent
unbounded allocations from malformed files. This is a BASIC-32 runtime safety
limit, not a platform limit.

## 8. Errors

Filesystem failures, unopened or invalid channels, unexpected EOF during a
binary read, malformed binary string lengths, and invalid binary positions
produce distinct VM errors. An `OPEN` on an already-open channel is rejected.
EOF on a channel that is not readable is also rejected.

## 9. Portability

The filesystem API uses opaque `void *` handles and callbacks. The reference
backend stores `FILE *` privately in `fs_stdio.c`. A DOS, Windows, embedded, or
custom-OS backend can replace that file without changing VM or compiler code.

## Modos binários da camada de plataforma (etapa 14)

A interface de filesystem também oferece `B32_FS_MODE_BINARY_INPUT` e
`B32_FS_MODE_BINARY_OUTPUT`, destinados à leitura e gravação de contêineres
binários do compilador. O backend stdio os mapeia respectivamente para `rb` e
`w+b`. O modo BASIC `BINARY` usado por `OPEN ... FOR BINARY` mantém seu contrato
de leitura/gravação aleatória e não é substituído por esses modos de ferramenta.
