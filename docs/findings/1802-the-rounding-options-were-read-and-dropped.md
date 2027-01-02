# Finding 1802 — the rounding options were read, validated and dropped

## What was asked

`ROADMAP.md` Wave 2 row 10 and `docs/tasks/1311-the-rest-of-intl.md` both list
`Intl.NumberFormat`'s four 2023 rounding options as unbuilt. The code agreed:
`SetNumberFormatDigitOptions` read `roundingIncrement`, `roundingMode`,
`roundingPriority` and `trailingZeroDisplay`, threw on the values the standard
refuses, and kept none of them. The comment over the block said so in one line —
"the rounding they ask for is not implemented" — and `resolvedOptions()`
reported four constants.

## What the oracle said

Node v22.22.3, `Intl.NumberFormat('en-US', …)`:

```
roundingMode over {maximumFractionDigits: 0} on 2.5:
  ceil 3 · floor 2 · expand 3 · trunc 2 · halfCeil 3 · halfFloor 2 ·
  halfExpand 3 · halfTrunc 2 · halfEven 2
roundingIncrement under {maximumFractionDigits: 2, minimumFractionDigits: 2}:
  25 on 1.23 is 1.25 · 5 on 1.13 is 1.15 · 2 on 1.23 is 1.24
resolvedOptions(): roundingIncrement 1 · roundingMode "halfExpand" ·
  roundingPriority "auto" · trailingZeroDisplay "auto"
```

And the four refusals, in the order the standard asks them: the increment's own
range (`roundingIncrement: 3` is a `RangeError` even under significant digits),
then the rounding type (`TypeError` when significant digits or a priority are in
force), then the fraction-digit pair (`RangeError` "maximumFractionDigits value
is out of range" when the minimum and the maximum differ).

## What the oracle found

The base engine answered all of it with one rounding and four constants:

| probe | base (`/tmp/litebird-main`) | Node v22.22.3 |
| --- | --- | --- |
| the nine modes on `2.5` | `3 3 3 3 3 3 3 3 3` | `3 2 3 2 3 2 3 2 2` |
| `ceil` on `-0.5` | `-1` | `-0` |
| increments 1, 5, 25, 5000 on `123456` | `123,456` four times | `123,456 123,455 123,450 125,000` |
| `lessPrecision` on `1.2345678` with 0 fraction and 3 significant digits | `1.23` | `1` |
| `stripIfInteger` on `1` with two minimum fraction digits | `1.00` | `1` |
| `{roundingIncrement: 3}` | `1` | `RangeError` |
| `{maximumSignificantDigits: 2, roundingIncrement: 5}` | `1` | `TypeError` |
| `resolvedOptions()` of `{}` | `,,,` | `1,halfExpand,auto,auto` |

Two of the four were worse than silence. `roundingIncrement` was validated —
a value of 3 or 5001 threw, so a script could see that the engine knew the rule —
and then ignored, so `{roundingIncrement: 25}` formatted exactly as
`{roundingIncrement: 1}`. `resolvedOptions()` reported the four constants for
every format, which is a plain lie about a format that asked for `halfEven`.

test262's `intl402` puts the size of it at 30 tests: on `main` as it stands
after the merge, 3,394 tests with 665 passing, and 30 of the failures name these
four options.

## What changed

`src/js/BuiltinsIntl.cpp` only. One rounder on the digit string
(`round_fixed`) replaces the two ties-away implementations that were there —
`round_fraction`'s carry loop and `round_at`'s — and answers all nine modes, an
increment that is any of the ten the standard allows, and a sign that comes from
the value. `roundingPriority` computes both answers and keeps one, in the
standard notation and in the exponent notations; `trailingZeroDisplay` strips
the fraction zeros of an integer; the four options are validated in the
standard's order and in Node's sentences; and `resolvedOptions()` reports them.

## What it is measured with

- **`tests/suites/1802-intl-numberformat-rounding-options.cpp`** — 68 lines of
  Node v22.22.3's own output, over the nine modes, the ten increments, the four
  refusals, the two priorities and their ties, the strip under three notations,
  and the resolved values. Green.
- **test262 `intl402`, before and after** — 3,394 tests: **665 pass on the base
  as it stands after the merge of `main`, 695 on this branch, 30 pass in now and
  not in before, 0 lost.**
- The 23 `Intl` and notation suites of `tests/suites`, each alone, green.

## What is still open

`Intl.PluralRules` refuses the same four options by name, and keeps refusing
them: it carries no rounding of its own. No compact pattern above 10^14, and
`percent`'s 1e308 remain as Phase 1750 left them.
