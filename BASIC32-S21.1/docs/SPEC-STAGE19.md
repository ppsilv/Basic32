# BASIC-32 Stage 19

Stage 19 adds advanced source-level debugging, integer/math and base-conversion
intrinsics, and project installation/distribution support.

## Debugger commands

- `next` / `n`: execute the current BASIC statement, stepping over nested
  `SUB`/`FUNCTION` calls.
- `finish` / `out`: continue until the current procedure returns to its caller.
- `backtrace` / `bt`: display active procedures from most recent to main.
- `print ARRAY(INDEX)`: display one INTEGER or STRING element.

Existing `step`, `continue`, breakpoints, scalar inspection and array-bound
inspection remain available. The VM exports a narrow debug API for frame and
array inspection; the debugger does not inspect VM internals directly.

## New integer intrinsics

- `GCD(A, B)`: non-negative greatest common divisor.
- `LCM(A, B)`: non-negative least common multiple; zero if either argument is
  zero.
- `CLAMP(VALUE, LOWER, UPPER)`: restrict a value to an inclusive range;
  LOWER greater than UPPER is an intrinsic argument error.
- `ISODD(VALUE)` and `ISEVEN(VALUE)`: return BASIC TRUE (-1) or FALSE (0).

All inputs and results are signed 32-bit integers. Overflow is reported as a
runtime error; `GCD(-2147483648, 0)` therefore reports overflow because its
positive result cannot be represented as INTEGER.

## Base conversions

- `HEX$(INTEGER)`, `OCT$(INTEGER)`, `BIN$(INTEGER)` return uppercase
  hexadecimal, octal and binary strings.
- `HEXVAL(STRING)`, `OCTVAL(STRING)`, `BINVAL(STRING)` parse strings in bases
  16, 8 and 2.

Negative formatted values use a leading minus and magnitude digits, for
example `HEX$(-255)` returns `-FF`. Parsing accepts an optional sign and
surrounding ASCII whitespace; it does not accept `0x`, `0o` or `0b` prefixes.
Invalid digits cause numeric-conversion errors, and values outside INTEGER
range cause overflow errors.

## Bytecode

The container version is 1.4. No new opcode is required; Stage 19 extends the
intrinsic identifier range carried by `BC_CALL_INTRINSIC`. The current runtime
reads 1.0 through 1.4. Runtimes predating 1.4 reject files using the new
intrinsic identifiers.

## Distribution

`make install` installs `basic32`, documentation, specifications, examples and
a man page. `PREFIX` and `DESTDIR` are supported. See `INSTALL.md`.
