# BASIC-32 User Guide

Current package version: **0.21.0**. The `.b32` bytecode container is B32C
1.5. The language is a BASIC-32 dialect, not a full GW-BASIC or QuickBASIC
compatibility implementation.

## Build

The source is ANSI C / ISO C90. From the project root:

```sh
make
```

This builds `build/basic32` and runs the complete test suite. To build only the
compiler/runtime executable, use `make basic32`.

## Run a source program

```sh
./build/basic32 examples/hello.bas
```

## Compile to portable bytecode

```sh
./build/basic32 -c examples/recursion.bas
./build/basic32 examples/recursion.b32
```

Choose an output name with `-o FILE.b32`. Use `--dump-bytecode` to inspect the
instruction stream.

## Debug a program

```sh
./build/basic32 --debug examples/debugger.bas
```

Commands include `step`, `next`, `finish`, `continue`, `break LINE`,
`delete LINE`, `print NAME`, `print ARRAY(INDEX)`, `backtrace`, `list`,
`where`, `help`, and `quit`.

## Language essentials

BASIC-32 has signed 32-bit INTEGER values, DOUBLE floating-point values and
byte-oriented dynamic STRING values. Declare floating-point variables with
`DIM X AS DOUBLE`; decimal literals include `2.1` and `-1.0`. INTEGER values
are promoted to DOUBLE in mixed numeric expressions and when assigned to a
DOUBLE destination. It supports typed arrays, SUB/FUNCTION, recursion, structured loops,
SELECT CASE, DATA/READ/RESTORE, file and console I/O, video commands, error
handlers, and intrinsic functions. See `SPEC-GRAMMAR.md` and the individual
`SPEC-*.md` files for normative details and current limitations.

## Conformance and limitations

The current implementation status and known limits are listed in
`SPEC-STATUS.md`. Reproducible golden programs and installation checks are
described in `CONFORMANCE.md`.

## Install

```sh
sudo make install
```

The default prefix is `/usr/local`. Override it with `make install PREFIX=/opt`.
For package staging, use `make install DESTDIR=/tmp/package-root PREFIX=/usr`.
See `INSTALL.md` for details.
