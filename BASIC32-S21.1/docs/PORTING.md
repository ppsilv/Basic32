# BASIC-32 Porting Guide

The compiler core, bytecode loader, VM and runtime libraries must not call
platform APIs directly. A port should implement the platform contracts and
link the corresponding backend.

| Service | Public contract | Reference backend |
|---|---|---|
| Memory | `src/platform/memory/memory.h` | `memory_stdlib.c` |
| Console | `src/platform/console/console.h` | `console_stdio.c` |
| Video | `src/platform/video/video.h` | `video_ansi.c` |
| Filesystem | `src/platform/filesystem/fs.h` | `fs_stdio.c` |
| Clock | `src/platform/clock/clock.h` | `clock_posix.c` |
| Keyboard | `src/platform/keyboard/keyboard.h` | `keyboard_posix.c` |

Keep the public headers unchanged where possible. Implementations must follow
the callback return-value contracts documented in each header. Add isolated
backend tests under `tests/platform/` and run the full suite after changing a
backend.

The `.b32` container is serialized field-by-field in little-endian form. Do
not write native C structures or depend on host `long` size, alignment, or
endianness. The virtual machine consumes the same bytecode on every host.

## Stage 20 boundary audit

Run `make test-platform-boundaries` after implementing a backend. The audit
checks that compiler, VM, runtime, driver and debugger modules do not include
or call known native platform interfaces directly. This static check is a
guardrail, not a proof that a new backend is correct; isolated backend tests
and the complete `make test` conformance run are also required.

The supplied reference target is Linux/POSIX with an ANSI-compatible terminal.
No Windows, DOS or embedded backend is included in version 0.21.0. See
`PORTABILITY-MATRIX.md` before claiming another target as supported.
