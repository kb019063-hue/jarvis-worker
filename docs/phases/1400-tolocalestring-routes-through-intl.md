# Phase 1400: `Number`, `BigInt`, and `Date` `toLocaleString` route through `Intl`

ROADMAP.md Wave 2 row 10;
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1400](../findings/1400-tolocalestring-bypassed-intl.md).

## What was wrong

`Number.prototype.toLocaleString`, `BigInt.prototype.toLocaleString`, and
`Date.prototype.toLocale{,Date,Time}String` bypassed `Intl`, ignoring their
`(locales, options)` arguments and returning fixed unlocalized strings.
`Array.prototype.toLocaleString` and `%TypedArray%.prototype.toLocaleString`
invoked element `toLocaleString` with `{}` instead of forwarding `(locales,
options)`, `Intl.NumberFormat` forced `js_to_number` (throwing `TypeError` on
`BigInt`), `locale_list` / `apply_options` / `apply_date_options` skipped
ECMA-402 validation on `null`, non-string/non-object locale elements,
`localeMatcher`, and `formatMatcher`, and `apply_date_options` dropped the
leading zero on 24-hour hours whenever a date accompanied `second` even when no
`timeZoneName` was requested (`03:04:05` became `3:04:05` in `en-GB`, `fr-FR`,
and `de-DE`).

## What changed

- `include/litebird/js/BuiltinsIntl.hpp` & `src/js/BuiltinsIntl.cpp`:
  - Added `DateLocaleMode` (`AnyAll`, `DateOnly`, `TimeOnly`),
    `intl_to_locale_string_number(value, locales, options)`, and
    `intl_to_locale_string_date(time_ms, locales, options, mode)`.
  - Added ECMA-402 §11.1.1 `to_date_time_options`: returns a null-prototype
    defaults object when `options === undefined` (isolating `Object.prototype`),
    throws `TypeError` on `null`, boxes primitives via `js_to_object`, wraps
    with `out->prototype = src.as_prototype()`, probes and caches mode-specific
    component properties (`dateStyle`/`timeStyle` incompatibility enforced
    without mutating the caller's object), and injects missing date/time defaults.
  - Updated `locale_list` per ECMA-402 §9.2.1 (`null` -> `TypeError`,
    non-string/non-object elements -> `TypeError`, sparse-hole check via
    `has_property`, GC-safe `ListWalkRoots` across user getters).
  - Updated `apply_options` and `apply_date_options` (`null` -> `TypeError`,
    primitive `js_to_object`, `localeMatcher` and `formatMatcher` validation)
    and tightened the 24-hour `unpadded` rule to
    `!second.empty() && !zone_name.empty() && !state.clock12 && state.locale != "en-US"`.
  - Updated `format_number` to use `ToPrimitive(..., Number)` + exact `BigInt`
    formatting via `bigint_to_string`, sharing `apply_number_affixes` across
    `Number` and `BigInt`.
- `src/js/BuiltinsNumber.cpp`, `src/js/BuiltinsBigInt.cpp`,
  `src/js/BuiltinsDate.cpp`: routed `Number.prototype.toLocaleString`,
  `BigInt.prototype.toLocaleString`, and `Date.prototype.toLocale{Date,Time,}String`
  (verifying `time_slot` and short-circuiting `NaN` -> `"Invalid Date"` before
  reading `locales`/`options`) through `Intl` while keeping `.length === 0`.
- `src/js/BuiltinsArray.cpp` & `src/js/TypedArray.cpp`: forwarded
  `(locales, options)` to element `toLocaleString` calls; in `TypedArray.cpp`,
  passed unboxed `element` as receiver and guarded `element.is_nullish()` so a
  shrinking resizable `ArrayBuffer` yields `""` for out-of-bounds indices.
- `tests/suites/1400-tolocalestring-routes-through-intl.cpp`: added unit and
  differential test suite covering `.length === 0`, `Number`/`-0`/`BigInt`,
  all 3 `Date` modes and 4 locales, `ToDateTimeOptions` `Object.prototype`
  isolation and single-get behavior, `Function` options, `NaN` precedence,
  tainted `Intl`, `Array`/`TypedArray` 2-arg forwarding, shrinking RAB OOB, and
  GC stress inside getters.

## Verification

- Differential checks against **Node v22.22.3**: **261 / 261**, **17 / 17**
  adversarial cases, and **8 / 8** function-option / sparse-locale checks match
  byte-for-byte (**0 diffs**).
- `tc39/test262` (`2e58f87d8350`):
  - `intl402/Date`: **12 / 12** (up from 10 / 12)
  - `intl402/Array`: **2 / 2** (up from 1 / 2)
  - `intl402/TypedArray`: **1 / 1**
  - `built-ins/{Number,BigInt,Date/toLocale{Date,Time,},Array}/prototype/toLocaleString`: **25 / 25**
  - `built-ins/TypedArray/prototype/toLocaleString`: **39 / 39** (up from 38 / 39)
  - `intl402/Number`: **6 / 7** (up from 5 / 7)
  - `intl402/BigInt`: **8 / 11** (up from 6 / 11)
  - `intl402/{DateTimeFormat,NumberFormat}`: **177 / 497** (`88/246` + `89/251`, up from 170 / 497)
  - `intl402/ListFormat`: **76 / 81** (unchanged)
- `make -j2 test`: **1,224 / 1,224** engine suites + **114 / 114** cross-origin checks.
- `make js-conformance`: **1,202 / 1,203**; `make dom-conformance`: **678 / 678**;
  `make url-conformance`: **1,188 / 1,188**; `make verify-bytecode`: **1,007 / 1,007**;
  `make test262-runner-self-test`: **14 / 14**; `make wpt`: **10,135 / 10,390** (255 listed).
- `make -j1 asan-suite SUITE=tests/suites/1400-tolocalestring-routes-through-intl.cpp`
  and ASan+UBSan runs of `1311`, `1321`, `1354`, `1360`, `1364`, `1384`, `1400`,
  and `1347`: all passed.

## What is still open

Remaining `intl402/Number` (`throws-same-exceptions-as-NumberFormat.js`, 1/7) and
`intl402/BigInt` (`de-DE.js`, `en-US.js`,
`throws-same-exceptions-as-NumberFormat.js`, 3/11) failures depend on
**significant digits** (`maximumSignificantDigits`), tracked in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
