# BASIC-32 Source Diagnostics — Stage 18

## 1. Compile-time diagnostics

Lexer, parser, semantic-analysis and code-generation errors are reported with:

```text
path.bas:LINE:COLUMN: category: message
  LINE | source text
      |     ^
```

The caret column is one-based. Up to 200 source bytes are displayed for a line; longer lines are shortened. If a parser error points to the empty line after a final newline (commonly an unterminated block at EOF), the previous source line is shown and the caret is placed at its end.

## 2. Runtime diagnostics

Runtime errors in `.bas` execution include the same source excerpt and caret using the line and column stored on the failing bytecode instruction.

For `.b32` input, the runtime still reports the original source line and column embedded in bytecode, but cannot display a source excerpt because the source is not embedded in the current bytecode format.

## 3. Diagnostic ownership

The driver owns source presentation. Lexer, parser, semantic analyzer, code generator and VM report structured error codes and source coordinates; they do not print, open files or access the operating system. The driver renders diagnostics through `B32_CONSOLE` and uses the source buffer it already loaded through `B32_FILESYSTEM`.
