# BASIC-32 — DOUBLE floating-point support (Stage 21)

## 1. Scope

Stage 21 adds the scalar type `DOUBLE` while preserving the existing `INTEGER`
and `STRING` behavior. The implementation uses the host C `double` type and
standard conversion routines. No native C structure or raw host floating-point
representation is written to a `.b32` file.

## 2. Declarations and literals

`DOUBLE` is explicit; a variable without a type declaration and without `$`
continues to be INTEGER. Arrays are homogeneous and may be declared as DOUBLE.

```basic
DIM X AS DOUBLE
DIM VALUES(10) AS DOUBLE
X = 2.1
X = -1.0
X = .5
X = 2.
```

Decimal literals accept digits before and/or after the decimal point, with at
least one digit overall. Exponent notation such as `1.25E3` is not currently
part of the language grammar. The sign is an operator in ordinary expressions.
The lexer preserves the literal spelling; semantic analysis validates its
conversion and range.

## 3. Arithmetic, promotion and comparison

- Unary `+` and `-` accept INTEGER or DOUBLE and preserve the operand type.
- `+`, `-`, `*`, `/` and `^` accept numeric operands. If either operand is
  DOUBLE, the result is DOUBLE; otherwise the existing INTEGER behavior is kept.
  DOUBLE exponentiation accepts fractional and negative exponents (for example,
  `2.0 ^ -2.0` gives `0.25`); integer-only exponentiation keeps its existing
  nonnegative-exponent rule.
- Mixed comparisons between INTEGER and DOUBLE are supported and return
  INTEGER (`-1` for true, `0` for false).
- `MOD`, `AND`, `OR`, `XOR` and `NOT` remain INTEGER operations.
- `INTEGER` is promoted automatically to `DOUBLE` when assigned to a DOUBLE
  destination, passed to a DOUBLE parameter, stored in a DOUBLE array, or
  consumed by a DOUBLE READ destination. There is no implicit DOUBLE-to-INTEGER
  conversion.
- Numeric/STRING conversions are not implicit.

Integer-only programs retain their existing arithmetic and overflow behavior.
`FOR` control variables remain INTEGER in this stage. Existing integer math
intrinsics retain their prior contracts unless separately documented.

## 4. INPUT, arrays, procedures and DATA

`INPUT` accepts decimal values for DOUBLE variables and DOUBLE array elements.
A malformed or out-of-range input follows the existing VM input-error path.

DOUBLE arrays are one-dimensional, homogeneous, initialized to `0.0`, and
obey the existing `OPTION BASE` and bounds rules. INTEGER values may be assigned
to them by promotion; a DOUBLE value cannot be assigned to an INTEGER array.

SUB/FUNCTION parameters and FUNCTION return types may use `AS DOUBLE`. An
INTEGER actual argument may be promoted for a DOUBLE parameter. Array parameters
retain the existing by-reference behavior and require a matching array type.

`DATA` accepts INTEGER, DOUBLE and STRING literals. A DOUBLE DATA item is read
into a DOUBLE destination; INTEGER DATA may also be promoted into a DOUBLE
destination. A DOUBLE DATA item cannot be read into an INTEGER destination.
`RESTORE` retains its existing cursor and label semantics.

## 5. PRINT formatting

DOUBLE values are formatted with up to 15 significant decimal digits using the
C `%g` formatting convention. When the formatted value has no decimal point
and no exponent, `.0` is appended so a DOUBLE remains visually distinguishable
from an INTEGER (for example `5.0`). Exponential notation may appear for values
whose magnitude makes `%g` choose it. Exact final decimal formatting depends
on the host C library.

## 6. Bytecode B32C 1.5

Stage 21 increments the bytecode minor version from 1.4 to 1.5. The 36-byte
header and little-endian field serialization remain unchanged. New elements:

- `BC_PUSH_F64` carries the original decimal text in the instruction text field;
  the VM converts it to C `double` when the instruction executes.
- `B32_TYPE_DOUBLE` is valid for scalar declarations, arrays, procedure return
  types, parameters and DATA records.
- DOUBLE DATA records store the decimal spelling in their text field; the
  integer field is zero.

The 1.5 loader continues to load B32C minor versions 1.0 through 1.4. Older
runtimes are not expected to load 1.5 bytecode. See
`SPEC-BYTECODE-FILE.md` for the exact container and validation rules.

## 7. Known limits

- Exponent notation is not supported in source literals.
- No implicit conversion from DOUBLE to INTEGER is provided.
- `FOR` loop control variables remain INTEGER.
- Existing integer-specific intrinsics and bitwise/logical operators are not
  silently redefined as floating-point functions.
- Precision and edge-case behavior are bounded by the host C `double`,
  `strtod`, math library and formatting implementation.

## 8. Tests and example

`examples/floating_point.bas` exercises decimal literals, negative values,
mixed arithmetic and comparisons, fractional and negative DOUBLE exponents,
DOUBLE arrays, DATA/READ, function return
values, parameter promotion and an array parameter. Tests also cover decimal
INPUT, including array elements, and source-to-bytecode roundtrips. Run:

```sh
make test-lexer test-parser test-semantic test-codegen test-arrays test-vm
make test-conformance
```
