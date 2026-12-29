# BASIC-32 Debugger Quick Reference

Start with source or bytecode:

```sh
basic32 --debug program.bas
basic32 --debug program.b32
```

| Command | Meaning |
|---|---|
| `step` / `s` | Step into: execute one BASIC statement |
| `next` / `n` | Step over SUB/FUNCTION calls |
| `finish` / `out` | Run until the current procedure returns |
| `continue` / `c` | Run until a breakpoint or termination |
| `break LINE` | Set a source-line breakpoint |
| `delete LINE` | Remove a breakpoint |
| `print NAME` | Inspect a scalar or array bounds |
| `print ARRAY(INDEX)` | Inspect one array element |
| `backtrace` / `bt` | Show active procedures, most recent first |
| `list` | Display the next source line |
| `where` | Display current location |
| `help` | Display command help |
| `quit` / `q` | Stop the debug session |

Breakpoints are source-line based; at most 64 may be active. When debugging a
`.b32` file, source line and column metadata remains available, but source text
is not embedded in the portable bytecode container.
