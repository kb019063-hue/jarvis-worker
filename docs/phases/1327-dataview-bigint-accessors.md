# Phase 1327: DataView BigInt accessors

ROADMAP.md Wave 2 row 8; [finding 1327](../findings/1327-dataview-had-no-bigint-accessors.md).

## What was wrong and what changed

A DataView could read and write Numbers but not `getBigInt64`, `getBigUint64`,
`setBigInt64` or `setBigUint64`. The four methods now read and write the
exact 64 bits using the existing byte-order machinery and BigInt limbs, never
rounding through a double. Reads interpret signed two's-complement values;
writes reduce modulo 2^64. Setters use ToBigInt, so numbers throw, strings
and booleans convert, and object conversion uses the number hint. After
observable offset/value conversions, the view is checked again for detachment,
resize and bounds. Immutable buffers use the existing setter refusal.

## Verification

- `tests/dom/1327-dataview-bigint.{html,js}` and `tools/watch/try.sh`: Chromium
  158, **211 readings**, 199 differing on main and 2 with the change, **197 mended,
  LOST 0**. Includes endianness, boundaries, wrapping, conversion, brands,
  detached/resized buffers, 160 seeded large-integer/byte-order readings, and the two controls for the existing bug below.
- `python3 tools/conformance/run_test262.py --jobs 2 --binary before=... --binary now=build/litebird built-ins/DataView`:
  **463 → 501 / 560**, 38 gained, 0 lost, including tests that had passed
  only because the method was absent and threw a TypeError.
- Same command over `built-ins/ArrayBuffer`, `built-ins/DataView`,
  `built-ins/TypedArray`, `built-ins/TypedArrayConstructors`, and
  `built-ins/Uint8Array`: **1,995 → 2,033 / 3,042**, 38 gained, 0 lost.
- `make -j2 suite SUITE=tests/suites/1327-dataview-bigint.cpp`: passed.

## Still open

`BigInt64Array`, `BigUint64Array`, and `SharedArrayBuffer` are separate
roadmap work. [A nondecimal multi-limb BigInt parser bug](../tasks/1327-nondecimal-bigint-multiple-limbs.md)
predates these accessors; both a direct `BigInt` call and a setter using the
same conversion show it. The two differing browser readings above are that
bug, not hidden behind a special-case conversion here.
