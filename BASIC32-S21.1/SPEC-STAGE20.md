# BASIC-32 — Stage 20: consolidation and release preparation

## Goals

Stage 20 prioritizes consistency, repeatability and honest platform support
rather than new BASIC statements. It consolidates the implementation from
Stages 1–19 and prepares a measured path to a future 1.0 release.

## Changes

1. Adds a conformance harness that runs deterministic `.bas` programs through
the driver and compares exact output both for direct source execution and for
compile-to-`.b32` followed by load-and-execute.
2. Adds B32C 1.3 and 1.4 compatibility fixtures and runtime execution checks;
   retains earlier 1.0, 1.1 and 1.2 fixtures.
3. Adds a platform-boundary audit for non-platform source modules.
4. Adds CLI smoke tests for command-line behavior.
5. Adds install/uninstall tests using a staging root; the host prefix is never
   modified by the test.
6. Centralizes the product version at 0.20.0.
7. Corrects stale architecture/version references and labels historical stage
   specifications as historical snapshots where necessary.
8. Documents current implementation status, supported reference platform,
   known limitations and remaining 1.0 release criteria.

## Language and bytecode compatibility

No new BASIC statement, intrinsic, opcode or `.b32` payload section is added in
this stage. The current B32C container remains major 1, minor 4. The loader
continues to accept documented minor versions 1.0 through 1.4.

## Conformance

Run `make clean && make`. The default test target includes unit suites,
conformance cases, platform-boundary audit, CLI smoke tests and staged
installation. See `CONFORMANCE.md`.

## Release status

Product version: `0.20.0`. Stage 20 is a consolidation milestone and does not
claim complete GW-BASIC/QuickBASIC source compatibility or completed
Windows/DOS/embedded ports. See `SPEC-STATUS.md`, `PORTABILITY-MATRIX.md` and
`RELEASE-CHECKLIST.md`.
