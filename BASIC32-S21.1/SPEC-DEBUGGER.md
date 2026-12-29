# BASIC-32 Interactive Debugger — Stages 18 and 19

## 1. Starting the debugger

Use `-g` or `--debug` when executing a `.bas` or `.b32` program:

```sh
basic32 --debug examples/debugger.bas
basic32 -g examples/debugger.b32
```

The debugger stops before the first executable BASIC statement. For `.bas`
input it can show source text. For `.b32` input it reports source line and
column stored in bytecode; the original source excerpt is unavailable unless
the `.bas` file is separately provided (not yet supported). `--debug` cannot
be combined with compile-only mode.

## 2. Commands

| Command | Alias | Meaning |
|---|---|---|
| `step` | `s` | Execute one BASIC statement and stop before the next |
| `next` | `n` | Step over nested SUB/FUNCTION calls |
| `finish` | `out` | Continue until the current procedure returns |
| `continue` | `c` | Continue until breakpoint or program termination |
| `break LINE` | `b LINE` | Set a source-line breakpoint |
| `delete LINE` | `d LINE` | Remove a breakpoint |
| `print NAME` | `p NAME` | Inspect a scalar or show array bounds |
| `print ARRAY(INDEX)` | — | Inspect one INTEGER or STRING array element |
| `backtrace` | `bt` | Show active SUB/FUNCTION frames and main |
| `list` | `l` | Display the next source line |
| `where` | `w` | Display current file, line and column |
| `help` | `h` | Display command help |
| `quit` | `q` | Stop the program normally |

The debugger supports up to 64 simultaneous line breakpoints. Duplicate
breakpoints are rejected. Breakpoints are checked at BASIC statement
boundaries and can trigger repeatedly when a loop revisits the same line.

`print` searches the current procedure's local variables first, then globals.
Strings are shown in double quotes. Arrays without an index are reported with
their inclusive lower and upper bounds. `print ARRAY(INDEX)` checks the array
bounds and displays the selected element. `backtrace` lists the active frame
first, followed by callers and `<main>`.

## 3. Stepping and frame inspection

`step` executes one BASIC statement. `next` executes the current statement but
steps over calls into SUB/FUNCTION, stopping when control returns to the current
frame. `finish` runs until the current procedure returns to its caller. These
operations preserve instruction limits, runtime error handlers, call frames and
GOSUB state.

The VM exposes a narrow debugging API for statement stepping, call-depth/frame
inspection, scalar variables and array elements. The debugger does not inspect
VM storage directly.

## 4. Source information and platform isolation

For `.bas` programs, diagnostics and debugger locations can show source lines
and caret markers. For `.b32`, line and column metadata remains available, but
source excerpts are not embedded in the bytecode.

Debugger output and command input use `B32_CONSOLE`. The debugger has no POSIX,
terminal or operating-system calls. Platform-specific input remains the
console backend's responsibility.

## 5. Current limitations

- No conditional breakpoints or watch expressions.
- `print` accepts variable names and simple `ARRAY(INDEX)` references, not
  arbitrary BASIC expressions or array slices.
- No reverse execution or historical variable snapshots.
- `.b32` debugging has line metadata but no embedded source excerpts.
- The command buffer is limited to 255 characters.
