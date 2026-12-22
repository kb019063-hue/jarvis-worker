# Nondecimal BigInt parsing scrambles multiple limbs

**Still open:** nondecimal BigInt strings and literals crossing the 32-bit
limb boundary can have incorrect digits. Found during Phase 1327's DataView
trial: both Chromium 158 and Node 22 answer
`BigInt('0x123456789').toString()` with `4886718345`; main answers
`38960125560`. A 33-bit binary string also differs, while all-ones hex can
match by coincidence. This affects `BigInt()` and literals as well as
`DataView.setBigInt64` and `setBigUint64`, which use the shared conversion.

## Files

`src/js/BigInt.cpp`, tests of BigInt parsing and conversions.

## Described in

ECMA-262 `StringToBigInt` / `StringIntegerLiteral`; Phase 1292 and
[Phase 1327](../phases/1327-dataview-bigint-accessors.md).

## Note

Compare independently with Node and Chromium around each 32-bit limb boundary
for binary, octal and hexadecimal, literals and strings, and retain decimal
and invalid-syntax controls. The 1327 browser trial includes both the direct
constructor and the setter as controls, so the shared fault is not hidden.
