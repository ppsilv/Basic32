# BASIC-32 — current implementation status (0.21.0 / Stage 21)

This file is the status index for the Stage 21 floating-point release. Historical
stage-specific specifications may preserve limitations that were true when
the stage was delivered; the notes at the top of those files identify such
snapshots. Current behavior must be checked against the implementation and the
current specifications listed here.

## Implemented and covered by tests

- **Compiler:** lexer, recursive-descent parser, AST, static semantic analysis,
  symbol/scoping checks, type inference, code generation and source locations.
- **Types:** signed 32-bit INTEGER, DOUBLE floating point and byte-oriented
  dynamic STRING. Unicode string semantics and explicit pointer types are not
  supported.
- **Control flow:** IF/ELSE, FOR/NEXT, WHILE/WEND, DO/LOOP, SELECT CASE,
  GOTO/GOSUB/RETURN, ON GOTO/GOSUB, EXIT and structured SUB/FUNCTION calls.
- **Procedures:** scalar parameters by value, arrays by reference, local and
  global variables, nested calls and recursion.
- **Arrays:** one-dimensional homogeneous INTEGER, DOUBLE or STRING arrays;
  base 0 by default and optional base 1 through OPTION BASE.
- **Data:** DATA/READ/RESTORE with typed values and label restoration.
- **Runtime:** INTEGER arithmetic with overflow checks, DOUBLE arithmetic, numeric promotion, intrinsic string and integer libraries,
  deterministic seeded pseudo-random generator, error handlers, DATA cursor
  and instruction execution limit.
- **I/O:** console PRINT/INPUT/LINE INPUT, file channels, text and binary file
  operations, CLS/LOCATE/COLOR, screen-size queries and INKEY$.
- **Host services:** memory, console, video, filesystem, clock and keyboard are
  accessed through independent contracts under `src/platform/`.
- **Tooling:** `basic32` CLI, `.b32` serialization/loading, interactive
  debugger, source diagnostics, install/uninstall and manual page.

## Current bytecode format

The current container is B32C major 1, minor 5, with a 36-byte header,
field-by-field little-endian serialization and CRC-32 payload validation. The
loader accepts minor versions 1.0 through 1.5. Version 1.5 adds DOUBLE
literals (`BC_PUSH_F64`), DOUBLE procedure types and DOUBLE DATA records. Older
runtimes are not expected to understand newer language features.

## Known language/runtime limits

- Arrays are one-dimensional. No REDIM or independently chosen lower and upper
  bounds are implemented.
- Strings are byte sequences; Unicode-aware indexing and case conversion are
  not promised.
- AND, OR, XOR and NOT are logical operators, not bitwise operators.
- File channels are limited to 16 per VM instance.
- The debugger has no conditional breakpoints, watch expressions, reverse
  execution or embedded source text in `.b32` files.
- There is no Windows, DOS or embedded platform backend in this release.
  Such ports must implement the public contracts and pass the platform and
  conformance suites.
- The language is a BASIC-32 dialect inspired by GW-BASIC/QuickBASIC, not a
  claim of complete source compatibility with either product or with every
  BASIC standard.

## Normative/current references

- `SPEC-GRAMMAR.md`: current syntax reference.
- `SPEC-FLOATING-POINT.md`: DOUBLE semantics and limitations.
- `SPEC-STAGE21.md`: Stage 21 scope and release record.
- `SPEC-FLOATING-POINT.md`: DOUBLE semantics and limitations.
- `SPEC-STAGE21.md`: Stage 21 scope and release record.
- `SPEC-FLOATING-POINT.md`: DOUBLE semantics and limitations.
- `SPEC-STAGE21.md`: Stage 21 scope and release record.
- `SPEC-SEMANTIC.md`: static types, symbols, scopes and validation.
- `SPEC-ARRAYS.md` and `SPEC-OPTION-BASE.md`: array behavior.
- `SPEC-VM.md`, `SPEC-ERRORS.md`, `SPEC-INTRINSICS.md`: execution contracts.
- `SPEC-FILESYSTEM.md`, `SPEC-INPUT.md`, `SPEC-VIDEO.md`, `SPEC-CLOCK.md`,
  `SPEC-KEYBOARD.md`: runtime and platform contracts.
- `SPEC-BYTECODE-FILE.md`: current `.b32` format and compatibility.
- `SPEC-DRIVER.md`, `SPEC-DEBUGGER.md`, `SPEC-DISTRIBUTION.md`: tools.
