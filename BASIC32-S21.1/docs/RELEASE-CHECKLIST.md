# BASIC-32 — release readiness checklist

## Stage 20 / version 0.20.0 consolidation

- [x] Consolidated executable version in `src/driver/version.h` and `VERSION`.
- [x] Full unit and integration suites run from `make`.
- [x] Golden output tests for source and `.b32` execution.
- [x] B32C 1.0–1.4 loader compatibility fixtures.
- [x] Platform-boundary audit integrated into `make test`.
- [x] CLI smoke tests integrated into `make test`.
- [x] Install/uninstall staging test integrated into `make test`.
- [x] Architecture and status documentation synchronized.
- [x] GCC/Clang strict C89 and sanitizer validation performed in the Stage 20
      build environment.


## Stage 21 / version 0.21.0 DOUBLE feature validation

- [x] DOUBLE literal recognition, semantic checks and code generation.
- [x] DOUBLE scalar variables, arrays, procedure parameters and returns.
- [x] Mixed INTEGER/DOUBLE promotion, arithmetic and comparisons.
- [x] DOUBLE INPUT, PRINT and DATA/READ.
- [x] B32C 1.5 writer/loader with B32C 1.0–1.4 compatibility retained.
- [x] `fibo.bas`, `mandel.bas` and `floating_point.bas` regression coverage.
- [x] Unit/integration suites, 33 conformance groups, platform audit and CLI.
- [x] Staged install/uninstall validation.


## Before declaring BASIC-32 1.0

- [ ] Run the complete Stage 21 package on the project's target Linux machine
      and record its compiler/version and test output.
- [ ] Decide whether Windows and DOS backends are release requirements; if so,
      implement and test them rather than treating the abstract interfaces as
      proof of a completed port.
- [ ] Review the grammar and all known limitations in `SPEC-STATUS.md` with
      representative user programs.
- [ ] Review integer overflow, memory ownership, binary-file parsing and error
      recovery with additional fuzz/property tests.
- [ ] Freeze the language and bytecode compatibility policy for 1.0.
- [ ] Produce source and binary distribution archives with checksums and a
      reproducible build record.
- [ ] Obtain user confirmation on the target platform before release.

Stage 21 version 0.21.0 is a feature milestone, not the 1.0 release.
