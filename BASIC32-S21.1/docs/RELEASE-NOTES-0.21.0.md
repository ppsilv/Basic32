# BASIC-32 0.21.0 — Stage 21: DOUBLE floating-point support

This release adds floating-point support while preserving existing INTEGER
semantics.

## Language

- Adds explicit scalar and array type `DOUBLE`.
- Adds decimal literals such as `2.1`, `-1.0`, `.5` and `2.`.
- Adds mixed INTEGER/DOUBLE arithmetic and comparisons.
- Promotes INTEGER to DOUBLE where the destination or parameter is DOUBLE;
  DOUBLE-to-INTEGER narrowing is rejected.
- Adds DOUBLE support to arrays, SUB/FUNCTION signatures, INPUT, PRINT and
  DATA/READ.
- Adds `examples/floating_point.bas`.

## VM and bytecode

- Adds DOUBLE values to VM stack, variables, locals, arrays and procedure calls.
- Adds bytecode opcode `BC_PUSH_F64`.
- Advances the `.b32` container from B32C 1.4 to B32C 1.5.
- Retains loader compatibility with B32C 1.0 through 1.4.
- Does not promise that older BASIC-32 runtimes can load B32C 1.5 files.

## Regression protection

- Keeps the INTEGER-only examples `fibo.bas` and `mandel.bas` in conformance.
- Adds a floating-point conformance case and VM/semantic/array tests.
- Keeps the Stage 20.1 numbered-line `FOR/NEXT` fix covered.

## Validation performed in the prepared package

- Unit and integration suites: passed.
- BASIC conformance: 33 groups passed.
- Platform boundary audit: passed.
- CLI smoke tests: passed.
- Staged install/uninstall test: passed.
- Direct execution: all 28 `.bas` examples compiled and ran; `fibo.bas`,
  `mandel.bas`, `parser_sample.bas` and `floating_point.bas` were checked
  explicitly. The floating-point sample also covers `2.0 ^ -2.0` = `0.25`.

Stage 21 / 0.21.0 is a feature milestone, not the 1.0 release.
