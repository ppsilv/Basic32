# BASIC-32 — portability matrix (0.21.0 / Stage 21)

## Architecture rule

Compiler, semantic analyzer, code generator, driver pipeline, VM, runtime and
debugger must not call native operating-system or terminal APIs directly.
Host services are provided through contracts under `src/platform/`. The
Stage 20 `make test-platform-boundaries` target checks the non-platform source
directories for a set of forbidden calls and headers.

## Supplied reference backends

| Service | Contract | Supplied backend | Notes |
|---|---|---|---|
| Memory | `memory.h` | `memory_stdlib.c` | Uses C library allocation. |
| Console | `console.h` | `console_stdio.c` | Uses standard C streams. |
| Filesystem | `fs.h` | `fs_stdio.c` | Uses standard C file I/O. |
| Video | `video.h` | `video_ansi.c` | Requires an ANSI-compatible terminal. |
| Clock | `clock.h` | `clock_posix.c` | Uses C time facilities; target file is the reference host implementation. |
| Keyboard | `keyboard.h` | `keyboard_posix.c` | Uses POSIX `select`, `termios` and descriptor I/O. |

## Validation status

- The source tree builds in ANSI C89 mode with GCC and Clang in the Stage 20
  validation environment.
- The Linux/POSIX reference build is the supported and exercised target.
- The platform boundary audit passes for compiler, VM, runtime, driver and
  debugger sources.
- Console, filesystem, video, clock and keyboard interfaces have isolated
  tests; the full BASIC conformance suite exercises the linked reference
  backends where applicable.

## Not supplied or not claimed

There is no Windows/Win32, DOS, BIOS, bare-metal or embedded backend in this
release. The architecture is designed to allow such ports, but they are not
considered validated until a backend is supplied, the platform tests pass, and
the full conformance suite is run on that target. ANSI terminal support also
depends on the terminal accepting the escape sequences used by `video_ansi.c`.

## Porting procedure

1. Keep each public header under `src/platform/` as the contract.
2. Implement one backend file per service (or a platform-specific backend set).
3. Link the selected backend instead of the reference backend in the build.
4. Add backend-specific isolated tests.
5. Run `make test-platform-boundaries` and the full conformance suite.
6. Record the tested compiler, target ABI, terminal/filesystem assumptions and
   known limitations in this matrix before claiming support.
