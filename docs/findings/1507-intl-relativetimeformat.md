# Finding 1507: `Intl.RelativeTimeFormat` was absent, and ICU rounds it differently from `NumberFormat`

**Date:** 2026-12-27
**Phase:** [`1507`](../phases/1507-intl-relativetimeformat.md)

`Intl.RelativeTimeFormat` was listed open in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md) and
undefined on `globalThis.Intl`.

## What was measured against Node v22.22.3

The first build answered the common values. Against Node's answers on the
rounding edges, three rules were needed, and none of them is the rule
`NumberFormat` uses.

1. **The number is rounded half to even on its shortest decimal form, at three
   fraction digits.** `NumberFormat` rounds half away from zero, so it writes
   `1.001` for `1.0005`; this pattern writes `1`. `0.0025` is `0.002` here and
   `0.003` there.
2. **The `auto` words are chosen from the value rounded to two fraction digits,
   after reading it to 17 significant digits.** `today` is chosen for `0.005`
   only when it is below the tie, `tomorrow` for `0.995`, and `1.005` is one.
   Reading the exact binary value instead gets `0.995` wrong (it sits just below
   the tie), and reading the shortest decimal instead gets `0.005` wrong.
3. **Plural forms follow the rounded number.** `1.0005` is `in 1 day`, not
   `in 1 days`, because the rounded text is `1`.

A negative value keeps its sign after rounding: `-0.0004` is `0 days ago`,
and `-0` is past. Numeric `auto` chooses `today` for `-0.0004`, because the
rounded value is zero.

Node's answers were used as the expected values for all 1,104 `format` checks
and 240 `formatToParts` checks in the suite. After the three rules, the probe
differences went to zero.

## Still open

Locales other than `en` and `en-US`. Node answers them; the engine refuses them
with a RangeError. `supportedLocalesOf` is not built, and `Intl.DurationFormat`
is not built (Node 22 does not ship it, so it cannot be measured against Node).
