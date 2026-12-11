# `JSON.stringify`, `Array.prototype.slice`, and `apply` read and write mapped `arguments` places

Phase 1028, [finding 1028](../findings/1028-json-slice-and-apply-bypassed-mapped-arguments.md).

## What was wrong

- `JSON.stringify(arguments)` treated `arguments` as an Array (`[1,2,3]`
  instead of `{"0":1,"1":2,"2":3}`), read `array_elements` instead of live
  mapped bindings, and accepted `arguments` as an array `replacer`.
- `Array.prototype.slice.call(arguments)` (and sibling array methods guarded by
  `dense_path`, `dense_readable`, `walk_present_indices`, `get_place`, and
  `includes`) took dense element fast paths that ignored `MappedArguments`.
- `Function.prototype.apply`, `Reflect.apply`, and `Reflect.construct` called
  `array_snapshot()` via `array_like_to_vector` when passed `arguments`, seeing
  entry-time values after a parameter was reassigned.

## What changed

- `src/js/BuiltinsJson.cpp`: excluded `ObjectClass::Arguments` from
  `JsonWriter`'s `replacer.is_array()` allow-list check and `write_value`'s
  `value.is_array()` array serialization branch so `arguments` serializes key
  by key via `own_keys()` and `get_property()`.
- `src/js/BuiltinsArray.cpp`: excluded `cell->exotic` and
  `ObjectClass::Arguments` in `dense_path`, `walk_present_indices`, `get_place`,
  and `Array.prototype.includes` so mapped and unmapped `arguments` go through
  `get_property` / `set_property` / `delete_property`.
- `src/js/BuiltinsObject.cpp`: excluded `exotic` and `ObjectClass::Arguments`
  from `array_like_to_vector`'s `array_snapshot()` shortcut so `apply`,
  `Reflect.apply`, and `Reflect.construct` read `length` and indices with
  `get_property`.

## Verification

- **Chromium 158 differential (`tools/watch/try.sh`):**
  - 4,533-line `ar.js` probe: `main 490`, with Phase 1028 `339`; **`151` mended,
    `0` lost** (remaining `339` are Task 75's `arguments[3] = 1` / `length = 1`
    cases).
  - 51-line extended probe (`JSON.stringify` edge cases, `slice`, `apply`,
    `Reflect.apply`, `Reflect.construct`, and `Array.prototype` mutators/readers):
    `main 36`, with Phase 1028 `2`; **`34` mended, `0` lost** (remaining `2` are
    `function*` generator parameter mapping, separate from this row).
- **Unit & conformance suites:**
  - `make -j2 test`: **946 / 946** suites passed (including new
    `tests/suites/1028-a-mapped-arguments-object-to-json-slice-and-apply.cpp`,
    verified against Node v22.22.3 with `0` diffs) and **114 / 114**
    cross-origin checks.
  - `./build/test_suite --gc-stress=42:4`: **946 / 946** suites passed.
  - `make js-conformance`: **1154 / 1158** (`99.7%`, `90/90` everyday probe).
  - `make dom-conformance`: **678 / 678** (`100.0%`, `68/68` everyday probe).
  - `make url-conformance`: **1188 / 1188** (`100.0%`).
  - `make wpt`: **9570 / 9824** (`0` unlisted failures).
  - `make diff-trees`: **6000 / 6000** (`0` differ).
- **test262 paired comparison (`2e58f87d8350`, `--binary before=<main a65a8f5> --binary now=build/litebird --jobs 2`):**
  - Default 21 directories: **15,448 → 15,448 of 15,686 (`98.5%`)**, `0` gained, `0` lost.
  - Whole suite (`annexB built-ins language`): **38,988 → 38,988 of 47,967 (`81.3%`)**, `0` gained, `0` lost.
- **Sanitizers:**
  - `make -j2 asan-suite SUITE=tests/suites/1028-a-mapped-arguments-object-to-json-slice-and-apply.cpp`
    → **PASSED** (`0` ASan/UBSan findings).
  - `make fuzz-pages` → `fuzz: 400 mutations, 0 finding(s)`.
  - `ASAN_OPTIONS=detect_leaks=0 python3 tools/conformance/run_js_conformance.py --binary build-asan/litebird --timeout 60 --show 10`
    → **1153 / 1158 (`99.6%`)**, `90 / 90` everyday probe, `0` crashes, `0` timeouts.
