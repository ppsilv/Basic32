# Integer Math Runtime

The `src/runtime/mathint.c` module is ANSI C89 and has no operating-system
references.

## Status

Operations return `B32_MATH_OK`, `B32_MATH_INVALID_ARGUMENT`, or
`B32_MATH_OVERFLOW`.

## Functions

- `b32_math_gcd(a,b)`: Euclidean algorithm over unsigned magnitudes; reports
  overflow if the non-negative result exceeds 2147483647.
- `b32_math_lcm(a,b)`: zero if either input is zero; otherwise divides by GCD
  before multiplication and checks the 32-bit positive result bound.
- `b32_math_clamp(value,lower,upper)`: inclusive clamp; requires lower <= upper.
- `b32_math_is_odd(value)` and `b32_math_is_even(value)`: return -1 or 0.

The BASIC intrinsics are `GCD`, `LCM`, `CLAMP`, `ISODD` and `ISEVEN`.
