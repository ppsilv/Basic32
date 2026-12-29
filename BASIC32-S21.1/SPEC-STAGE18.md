# BASIC-32 Stage 18

Stage 18 introduces richer compiler diagnostics and an interactive source-level debugger.

## Deliverables

1. Compile-time and runtime source excerpts with caret indicators.
2. Interactive debugger selected using `-g` / `--debug`.
3. Statement-level stepping.
4. Source-line breakpoints (up to 64).
5. Scalar and array metadata inspection.
6. Debugger tests through an injected console input stream.
7. C89-compatible implementation with no OS calls in compiler, VM or debugger modules.

## CLI

```sh
basic32 --debug program.bas
basic32 -g program.b32
```

The debugger accepts `step`, `continue`, `break LINE`, `delete LINE`, `print NAME`, `list`, `where`, `help` and `quit`.

## Files added

- `src/debugger/debugger.h`
- `src/debugger/debugger.c`

## Files extended

- `src/vm/vm.h` / `src/vm/vm.c`: debugger stepping and variable inspection APIs.
- `src/driver/driver.h` / `src/driver/driver.c`: debug option and source-context diagnostics.
- `src/driver/main.c`: `-g`, `--debug`, version `0.18.0`.
- `tests/driver/test_driver.c`: diagnostic-context checks and debugger integration tests.

The bytecode format is unchanged. Debugging relies on the existing line/column and statement-boundary information stored in instructions.
