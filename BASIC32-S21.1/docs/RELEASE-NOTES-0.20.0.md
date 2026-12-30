# BASIC-32 0.20.0 — Stage 20 Consolidation

This release consolidates the Stage 1–19 implementation and prepares the
project for a future 1.0 release. It is **not** the BASIC-32 1.0 release.

## Highlights

- Added a deterministic conformance suite for representative language
  programs, checking exact output from both `.bas` execution and `.b32`
  compile/load/execute round trips.
- Added load-and-execute regression fixtures for B32C 1.3 and 1.4. Earlier
  fixtures continue to cover 1.0, 1.1 and 1.2.
- Added an automated platform-boundary audit. Compiler, VM, runtime, driver and
  debugger sources are checked for direct operating-system and platform API
  calls; such calls belong under `src/platform/`.
- Added CLI smoke tests for version/help, source execution, bytecode creation,
  bytecode execution and bytecode dumps.
- Added install/uninstall staging tests using `DESTDIR`; tests never write to
  the host installation prefix.
- Centralized the product version as `0.20.0`.
- Corrected and synchronized the architecture and format documentation. The
  current `.b32` container remains B32C 1.4; Stage 20 does not change its
  layout or opcode set.

## Compatibility

The runtime continues to load B32C minor versions 1.0 through 1.4. Stage 20
adds no bytecode-format extension. A runtime from this release is backward
compatible with those documented formats; older runtimes are not guaranteed
to understand newer language features or bytecode produced by newer versions.

## Platform status

The reference backends in this source release are POSIX/ANSI-terminal oriented.
The compiler/runtime core is kept behind the public platform contracts, but
Windows, DOS and embedded backends are not claimed as implemented or validated
by this release.

## Validation

See `CONFORMANCE.md`, `PORTABILITY-MATRIX.md` and `RELEASE-CHECKLIST.md` for
reproducible validation commands and the current platform support statement.
