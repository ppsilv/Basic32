# BASIC-32 — Stage 21: DOUBLE floating-point support

## Goals

Stage 21 introduces decimal values without destabilizing the INTEGER behavior
that was consolidated in Stage 20.1. It is a feature release (0.21.0), not the
BASIC-32 1.0 release.

## Implemented

1. Lexer/parser support for decimal literals such as `2.1`, `-1.0`, `.5` and
   `2.`.
2. Static `DOUBLE` type for scalar variables, arrays, SUB/FUNCTION parameters
   and FUNCTION return values.
3. Semantic promotion from INTEGER to DOUBLE; no implicit narrowing from
   DOUBLE to INTEGER.
4. Mixed INTEGER/DOUBLE arithmetic and comparison, with DOUBLE results for
   arithmetic when either operand is DOUBLE.
5. DOUBLE-aware VM values, stack operations, storage, arrays, local frames,
   INPUT, PRINT, DATA and READ.
6. B32C 1.5 support for the `BC_PUSH_F64` opcode and DOUBLE metadata/data, while
   retaining load compatibility for B32C 1.0–1.4.
7. A new `examples/floating_point.bas` and regression coverage for compiler,
   semantic, runtime and bytecode roundtrip behavior.

## Deliberately unchanged

- INTEGER remains signed 32-bit and keeps its existing overflow checks.
- Existing integer-only programs such as `fibo.bas` and `mandel.bas` retain
  their expected output.
- FOR/NEXT control variables remain INTEGER.
- Existing integer-specific intrinsics and MOD/logical operations retain
  their existing contracts.
- B32C major version remains 1; the minor version advances to 5.

## Validation

The Stage 21 validation baseline is `make clean && make`, followed by
`make test-install` when it is being run separately. `make test` covers the
unit and integration suites, 33 BASIC conformance groups, platform boundary
audit, CLI smoke checks and staged installation. In the prepared build, the
following were also run directly:

- `examples/fibo.bas` — output `0112358132134`.
- `examples/mandel.bas` — 24 output rows, each 78 columns (the output begins
  with a newline before the first visible row).
- `examples/floating_point.bas` — expected decimal/mixed-type output.

The source conformance suite checks both direct `.bas` execution and the
compile-to-`.b32` / load-and-execute roundtrip for its golden programs.

## Release decision

Stage 21 is version 0.21.0. It is not promoted to 1.0 automatically. A 1.0
release still requires review on the project's target machine, a final review
of the language/bytecode compatibility policy and known limitations, and a
reproducible release archive/checksum record. Windows/DOS/embedded support
must not be claimed unless separate backends are implemented and validated.
