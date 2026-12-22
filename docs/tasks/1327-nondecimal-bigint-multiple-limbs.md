# Nondecimal BigInt parsing scrambles multiple limbs

**Done in Phase 1341** ([phase](../phases/1341-nondecimal-bigint-limbs.md),
[finding](../findings/1341-nondecimal-bigint-limb-order.md)): non-decimal
BigInt strings and literals now keep their digits in the correct little-endian
32-bit limbs, including a final partial limb. The shared conversion used by
`BigInt()`, literals, and `DataView.setBigInt64`/`setBigUint64` is repaired.

The original report was `BigInt('0x123456789').toString()` answering
`38960125560` where Node and Chromium answered `4886718345`. The parser now
assembles validated digits from least-significant to most-significant instead
of emitting source-order chunks. Decimal parsing and invalid-syntax controls
are unchanged.

**Still open:** none for this task. The phase's regression suite covers
binary, octal, hexadecimal, and decimal boundaries, literals, separators,
invalid syntax, and the DataView setters.

## Files

`src/js/BigInt.cpp`, `tests/suites/1341-nondecimal-bigint-limbs.cpp`.

## Described in

ECMA-262 `StringToBigInt` / `StringIntegerLiteral`; Phase 1292 and
[Phase 1327](../phases/1327-dataview-bigint-accessors.md), with the repair in
[Phase 1341](../phases/1341-nondecimal-bigint-limbs.md).

## Note

The reproducible check is
`make -j2 BUILD_DIR=build-pippin suite SUITE=tests/suites/1341-nondecimal-bigint-limbs.cpp`.
It failed on the original parser and passes after Phase 1341.
