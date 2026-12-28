# Finding 1400: `Number`, `BigInt`, `Date`, `Array`, and `TypedArray` `toLocale*` bypassed `Intl` and dropped arguments

**Date:** 2026-12-05
**Phase:** [`1400`](../phases/1400-tolocalestring-routes-through-intl.md)

`Number.prototype.toLocaleString`, `BigInt.prototype.toLocaleString`, and
`Date.prototype.toLocale{,Date,Time}String` did not route through `Intl`,
while `Array.prototype.toLocaleString` and `%TypedArray%.prototype.toLocaleString`
invoked element `toLocaleString` with no arguments (`{}`).

## Measurements against Node v22.22.3

Differential checks against **Node v22.22.3** (261 locale/option/BigInt/Date/Array/TypedArray
cases + 17 adversarial `Object.prototype`/getter/`Intl`-tainting cases + 8
function-option/sparse-locale cases, **0 diffs**) and `tc39/test262` (`2e58f87d8350`)
established six behaviors:

1. **24-hour hour padding without `timeZoneName` (`en-GB`, `fr-FR`, `de-DE`)**:
   `apply_date_options` previously dropped the leading zero (`3:04:05`)
   whenever any date component accompanied `second` (`any_date && !second.empty()`).
   Node v22.22.3 drops the zero **only** when both `second` and `timeZoneName`
   are present in the non-US 24-hour locales (`"2 January 2026 at 3:04:05 UTC"`
   and `"02/01/2026, 3:04:05 UTC"`), while keeping `"03:04:05"` without
   `timeZoneName` (`"02/01/2026, 03:04:05"`, `"02/01/2026 03:04:05"`,
   `"2.1.2026, 03:04:05"`).
2. **`Date` `NaN` short-circuit and evaluation order**: `Date.prototype.toLocale{,Date,Time}String`
   checks the `Date` brand (`time_slot`) first, returns `"Invalid Date"` on
   `NaN` before evaluating `locales` or `options`, and otherwise runs
   `CanonicalizeLocaleList(locales)` before `ToDateTimeOptions(options)` (`"en_US"`
   throws `RangeError` ahead of `{timeStyle: "short"}` `TypeError` on `toLocaleDateString`).
3. **ECMA-402 §11.1.1 `ToDateTimeOptions` wrapper**: When `options === undefined`,
   returning a null-prototype defaults object keeps `Object.prototype.year` from
   polluting unconfigured calls, whereas `{}` delegates to `src.as_prototype()`
   (so `Function`-valued options and prototype chains are preserved and getters
   on probed date/time properties run once without mutating caller objects).
4. **Exact `BigInt` formatting via `ToNumeric`**: `Intl.NumberFormat` and
   `Number`/`BigInt` `toLocaleString` convert via `ToPrimitive(..., Number)` and
   format `BigInt` operands from decimal digits (`bigint_to_string`) without
   IEEE-754 double truncation (`12344501000000000000000000000000000n`), while
   `-0` formats as `"-0"` (or `"0"` under `signDisplay: "negative"`).
5. **TypedArray receiver boxing & shrinking RAB safety**: `%TypedArray%.prototype.toLocaleString`
   now passes unboxed elements alongside `(locales, options)` and treats
   nullish out-of-bounds reads after a shrinking `ArrayBuffer.resize()` as `""`.
6. **Remaining test262 scope boundary**: The 4 remaining `intl402/Number` (`1/7`)
   and `intl402/BigInt` (`3/11`) failures all exercise `maximumSignificantDigits`,
   which remains tracked under significant-digit support in
   [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
