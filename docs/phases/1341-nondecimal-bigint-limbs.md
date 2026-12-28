# Phase 1341 — non-decimal BigInt limbs keep their place

**Phase 1341** ([task](../tasks/1327-nondecimal-bigint-multiple-limbs.md), finding
[1341](../findings/1341-nondecimal-bigint-limb-order.md)) repairs the shared
string-to-BigInt conversion for binary, octal, and hexadecimal input. The
fault crossed a 32-bit limb boundary and affected both literals and strings,
including the DataView setters that use the same conversion.

## What was wrong

`BigIntData` stores a magnitude in little-endian 32-bit limbs, but the
non-decimal parser emitted chunks while reading source digits from left to
right. It therefore put the most-significant complete chunk in the low limb.
A final partial chunk was also appended without aligning it to the high end
of the value. For example, both `BigInt('0x123456789')` and `0x123456789n`
answered `38960125560` instead of `4886718345`; a 33-bit binary string was
wrong as well.

## What changed

The non-decimal branch now validates and collects digits, then assembles them
from least-significant to most-significant. Each 32-bit chunk consequently
contains the low digits, and a final partial chunk becomes the high limb.
The existing prefix, digit, separator, and invalid-syntax checks remain in
place. Decimal parsing and the BigInt arithmetic/formatting code are
unchanged.

## Verification

- `make -j2 BUILD_DIR=build-pippin suite SUITE=tests/suites/1341-nondecimal-bigint-limbs.cpp`
  passes. The same suite failed on the unmodified parser at its first
  assertion, with `38960125560` where `4886718345` was required. It covers
  strings, literals, separators, invalid syntax, 32/64-bit boundaries, and
  `setBigInt64`/`setBigUint64`.
- The existing `1292-bigint-exists.cpp` and `1327-dataview-bigint.cpp`
  suites both pass with the change.
- `make -j2 BUILD_DIR=build-pippin test` passes: **1,184 engine suites** and
  **114 cross-origin checks**, with no failures.
- `python3 tools/conformance/run_js_conformance.py --binary build-pippin/litebird --jobs 2`
  passes at **1201/1203**; `bigint.dat` is **45/45**, and the two pre-existing
  failures are unchanged.
- A deterministic Node v22.22.3 differential probe compared 162 binary,
  octal, hexadecimal, and decimal values through both string conversion and
  a literal: **324 readings, identical output**. The permanent regression
  suite above is the reproducible check in this pull request.
- `python3 tools/ci/check_suites.py` passes; the new suite is a standalone
  file and no suite registry was edited.

## Still open

No limb-boundary parsing item remains for this task. The write-up does not
claim unrelated BigInt features or other parser semantics.
