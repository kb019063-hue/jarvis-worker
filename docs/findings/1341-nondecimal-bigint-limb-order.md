# Finding 1341 — non-decimal digits were assembled in source order

## What was wrong

The non-decimal BigInt parser treated source order as limb order. Source
digits are written most-significant first, while `BigIntData` limbs are
little-endian. Complete 32-bit chunks were consequently reversed in value,
and a final partial chunk was not positioned at the high end. This made
multi-limb hexadecimal, octal, and binary strings and literals numerically
wrong; the shared conversion also affected DataView's BigInt setters.

The reported `0x123456789` case returned `38960125560` instead of
`4886718345`. Values whose digits happened to fit one limb, or whose limbs
were all identical, could hide the defect.

## What changed

`src/js/BigInt.cpp` now collects the validated digits and assembles the
magnitude from the right. The low 32 bits are emitted first, including when
the final source chunk is only a partial limb. Syntax and separator handling
are unchanged, and no other BigInt operation was altered.

## Evidence

The new `tests/suites/1341-nondecimal-bigint-limbs.cpp` fails on the original
parser and passes after the change. Existing BigInt and DataView suites pass,
and a Node v22.22.3 differential probe matched all 324 string/literal readings
across 162 values. The phase write-up records the commands and boundaries.
