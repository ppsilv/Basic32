# BASIC-32 — Conformance and regression suite (0.21.0 / Stage 21)

The Stage 20/21 conformance suite runs selected programs through the public driver
API and checks exact output twice: once from `.bas` source and once after
compile-only serialization to `.b32` followed by loading and execution.

Run all validation:

```sh
make clean
make
```

Run the BASIC program conformance subset only:

```sh
make test-conformance
```

## Golden programs

The current suite covers:

| Program | Behaviors covered |
|---|---|
| `hello.bas` | basic PRINT and END |
| `recursion.bas` | FUNCTION, recursion and expression evaluation |
| `arrays.bas` | INTEGER/DOUBLE/STRING arrays and reference parameters |
| `fibo.bas` | integer arithmetic and FOR/NEXT regression |
| `line_numbered_loops.bas` | numbered nested loops and NEXT handling |
| `mandel.bas` | Mandelbrot output and bytecode roundtrip |
| `floating_point.bas` | DOUBLE literals, mixed arithmetic, arrays, DATA/READ, functions and comparisons |
| `select_case.bas` | CASE list, range, relational selector and ELSE |
| `option_base.bas` | one-based arrays |
| `data.bas` | DATA, READ, RESTORE and label restoration |
| `stage17.bas` | SELECT CASE, OPTION BASE and string intrinsics |
| `stage19.bas` | integer helpers and base conversions |
| `procedures.bas` | SUB/FUNCTION calls and return values |
| `parser_sample.bas` | declarations, FUNCTION, FOR/NEXT and block IF parser sample |
| `inline_if.bas` | inline IF branch boundaries, colon lists and following statements |

The fixture tests execute older B32C programs, and the bytecode I/O suite
checks loader compatibility for B32C 1.0 through 1.5. The Stage 21 example is
checked both as source and after serialization to `.b32` and reloading.

Time-dependent examples are not compared against fixed text. Clock behavior
is covered through injected callbacks in `test-clock` and VM tests.

## Other Stage 20/21 checks

- `make test-cli`: command-line help/version, source run, `.b32` compile/run,
  bytecode listing and invalid-option exit status.
- `make test-install`: installation to a temporary `DESTDIR`, execution of the
  staged binary, documentation/man-page checks and uninstall.
- `make test-platform-boundaries`: static check that compiler, runtime, VM,
  driver and debugger do not call native platform services directly.
- Compiler tests should also be run with GCC and Clang using
  `-ansi -pedantic -Wall -Wextra -Werror -O2`.
- When available, run the full suite with AddressSanitizer and
  UndefinedBehaviorSanitizer.

The conformance suite is an executable regression corpus, not a claim of full
GW-BASIC or QuickBASIC compatibility.

The current deterministic golden corpus contains 33 conformance test groups.
