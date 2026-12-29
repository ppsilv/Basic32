# Integer Base Conversion

The `src/runtime/strings.c` module implements base conversion without libc
formatting extensions and without floating point.

`HEX$`, `OCT$` and `BIN$` format an INTEGER in bases 16, 8 and 2. Digits are
uppercase; negative numbers use a leading minus followed by the magnitude.
There are no prefixes or padding. For example, `HEX$(-255)` is `-FF`.

`HEXVAL`, `OCTVAL` and `BINVAL` parse byte strings. They accept an optional
leading sign and surrounding ASCII whitespace. Digits must be valid for the
chosen base. Prefixes (`0x`, `0o`, `0b`) are not accepted. Empty strings,
invalid characters and overflow are reported distinctly.

All formatted and parsed values are constrained to signed 32-bit INTEGER.
