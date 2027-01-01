# Phase 1795 — the parts a number is written in

`docs/tasks/1311-the-rest-of-intl.md` has one sentence about this, and it was
written by Phase 1311 itself: "**`formatRange` and `formatRangeToParts`**;
`formatToParts` exists on `DateTimeFormat` since phase 1321 and on `NumberFormat`
not yet." A page that called it got `not a function`: the parts of a number were
a shape the engine could not answer, though it already wrote every one of them
in `format()`.

## What the oracle said

Chromium 158.0.0, 1 January 2027, through `tools/watch/chrome.sh`; Node
v22.22.3 answers the same lines but one, said below. "The engine" is `main`'s
answer before the change.

| asked | Chromium 158 | the engine |
| :--- | :--- | :--- |
| `new Intl.NumberFormat('en-US').formatToParts(1234.5678)` | `integer:1`, `group:,`, `integer:234`, `decimal:.`, `fraction:568` | `TypeError` |
| `{style:'currency',currency:'USD'}` of `-1234.5` | `minusSign:-`, `currency:$`, `integer:1`, `group:,`, `integer:234`, `decimal:.`, `fraction:50` | `TypeError` |
| `{style:'percent'}`, fr-FR, of `0.123` | `integer:12`, `literal:U+00A0`, `percentSign:%` | `TypeError` |
| `{notation:'compact'}` of `1234` | `integer:1`, `decimal:.`, `fraction:2`, `compact:K` | `TypeError` |
| `{notation:'compact',compactDisplay:'long'}`, de-DE, of `1.2e6` | `integer:1`, `decimal:,`, `fraction:2`, `literal:U+0020`, `compact:Millionen` | `TypeError` |
| `{notation:'compact'}`, fr-FR long, of `1000` | `compact:mille` | `TypeError` |
| `{notation:'scientific'}` of `0.000123` | `integer:1`, `decimal:.`, `fraction:23`, `exponentSeparator:E`, `exponentMinusSign:-`, `exponentInteger:4` | `TypeError` |
| `NaN` | `nan:NaN` | `TypeError` |
| `-Infinity` | `minusSign:-`, `infinity:∞` | `TypeError` |

## What changed

`src/js/BuiltinsIntl.cpp`, in the number formatter and nowhere else.

- `NumberText{type, value}`, the pair `formatToParts` answers, and the rule that
  `format()` is those parts written one after another. The number formatter now
  builds the parts and `format_number` joins them, so the two cannot disagree:
  the suite asserts that every row's parts join to `format()`'s own answer.
- `split_parts` is where the integer, `group` and `decimal` parts come from. It
  takes the text `grouped_integer` produced and splits it at the locale's
  separator, so a grouping rule (the four `useGrouping` values, `min2` leaving
  `1234` whole, and the `minimumIntegerDigits` padding before both) is written
  once. `split_text` is now the join of it.
- The compact path was split into `compact_build`, which decides the digits,
  whether CLDR has a short form here, and the pattern's text, and
  `compact_parts`, which names them: the separator a pattern writes (a plain
  space in the long forms, `U+00A0` in the short ones) is a `literal` and the
  word after it the `compact` part. French's `mille` is one `compact` part with
  no digits in front of it, which is what the browser answers.
- `append_exponent` names the mantissa's exponent: `exponentSeparator` `E`, a
  `exponentMinusSign` when it is negative, then the `exponentInteger`.
- `apply_number_affixes` answers parts too: `minusSign`/`plusSign` from the five
  `signDisplay` modes, `currency` where the locale writes it and a `literal` for
  the gap a code is written with, `nan` and `infinity` as themselves, and the
  percent sign.
- `formatToParts` is a method of `Intl.NumberFormat.prototype` with `length` 1,
  not an accessor, as ECMA-402 writes it; it throws the `TypeError` on a
  receiver that is not a `NumberFormat`, as `format`'s getter does.

## What the oracle found

- **A percent sign inside a compact pattern is not a `percentSign`.** Chromium
  and Node both answer `unit:%` for `{notation:'compact',style:'percent'}`, with
  a plain space before it where the four locales write a no-break space, and
  `percentSign:%` for every other style. That is ICU's own typing of the
  character, not the standard's table, and the engine follows it: `12 %` of
  fr-FR compact is `integer:12 literal:U+0020 unit:%`.
- **A compact pattern's separator is a part of its own.** `1.2 million` is
  `integer:1`, `decimal:.`, `fraction:2`, `literal:`, `compact:million`, and the
  separator the pattern carries is the literal: a plain space in the long
  forms, `U+00A0` in `1,2 M`, `1,2 Mio.`. German's short form below a million
  has no pattern at all, so `1234` is one `integer` part and nothing else.
- **Grouping is part of the parts list.** `10,000T` is `integer:10`, `group:,`,
  `integer:000`, `compact:T`; a `minimumIntegerDigits` of 5 pads inside the
  first group (`integer:00`, `group:,`, `integer:012`), and `useGrouping:
  false` writes one `integer` part.
- **One measured disagreement, named since Phase 1678.** `{notation:
  'scientific',style:'currency'}` of `-123456` is `fraction:235` in Chromium
  and `fraction:23` in Node: the browser drops a currency's own fraction digits
  under an exponential notation, Node keeps them, and the engine follows the
  browser. It is the one line of the phase's page on which the two references
  differ, and the suite's expected text is the browser's.

## What is measured, and by what

`tests/suites/1795-numberformat-format-to-parts.cpp`: one assert holding 77
lines, every one of them Chromium 158.0.0's own output for the page and script
of the phase, the same 77 in Node v22.22.3 but the exponential-currency line
above, and the engine's 77 identical to the browser's.

    tools/watch/chrome.sh /tmp/ftp/empty.html /tmp/ftp/suite.js > chrome.txt
    ./build/litebird --run-script /tmp/ftp/suite.js /tmp/ftp/empty.html > engine.txt
    diff chrome.txt engine.txt        # nothing

Every byte outside ASCII is written as a backslash, a `u` and four hex digits in the expected text, so the
`U+00A0` before a French `%` and a currency code, the `U+202F` between French
thousands, the `U+00A0` of `1,2 M` and the `U+0020` of `1.2 million` are all
visible in the suite's own lines.

The lines cover: the four locales; standard, percent, currency (symbol and
code) and unit-less styles; `notation` standard, `compact` (both widths) and
`scientific`/`engineering`; the four `useGrouping` values; `minimumIntegerDigits`,
`minimumFractionDigits` and both significant-digit options; the five
`signDisplay` modes; `NaN`, `±∞`, `-0`; strings, empty arguments and BigInt;
compact with percent, currency and a BigInt; the compact carries (`1e16` is
`10,000T`); a French `mille`, `1,1 millier` and `2 mille`; German's short forms
that have none; the `E` of an exponent, positive, negative and zero; and the
shape of the method itself (its `length`, its name, its descriptor, the array it
answers, the `TypeError`s of a wrong receiver and of a symbol, and that a row's
parts join to `format()`).

    make suite SUITE=tests/suites/1795-numberformat-format-to-parts.cpp   # 1 suite passed, each alone
    make suite SUITE=tests/suites/1311-intl-numberformat.cpp
    make suite SUITE=tests/suites/1360-intl-numberformat-sign-display.cpp
    make suite SUITE=tests/suites/1391-intl-pluralrules-answers-a-numbers-category.cpp
    make suite SUITE=tests/suites/1400-tolocalestring-routes-through-intl.cpp
    make suite SUITE=tests/suites/1668-intl-constructors-read-their-options-in-order.cpp
    make suite SUITE=tests/suites/1678-notation-and-significant-digits.cpp
    make suite SUITE=tests/suites/1750-compact-notation.cpp

All pass after the change: the parts are the text `format()` wrote before it,
and no `format()` line of those suites moved.

## Still open

- **`formatRange` and `formatRangeToParts`** are still absent from the
  prototype, as Chromium lists them and this engine does not; they are the next
  bullet of the task.
- **`unit` and `currencySign`** are still read and ignored, and the four 2023
  rounding options still refused by name.
- **The fuzz found four defects outside this slice**, and each is written into
  `docs/tasks/1311-the-rest-of-intl.md` rather than fixed here, because none of
  them is on a line of `formatToParts`: 2,538 measured lines (423 values,
  including 400 drawn from a fixed seed, each against six option sets drawn the
  same way over the four locales) left 356 that the engine answers differently.
  - 189 are a compact form under `style:'currency'` with `compactDisplay:'long'`:
    both references write the short word, because ICU builds its currency
    compact pattern from the short forms, and the engine writes the long one
    (`1,2 Tausend €` for `1234` where both answer `1234 €`).
  - 111 are a digit option named without its pair, which both references accept
    and the engine refuses: `{style:'currency', maximumFractionDigits:0}` of
    `1234` is `€1,234` in both and a `RangeError` here, `{style:'percent',
    minimumFractionDigits:2}` is `12.34%`, and `{minimumFractionDigits:5}` of
    `1.5` is `1.50000`. ECMA-402 takes `max(mnfd, default maximum)` for the
    other side of a pair only half named.
  - 54 are `style:'percent'`, nearly all the `double` scaling Phase 1750 named
    (`1e308` is `∞%` here), which shows in the compact and exponential lines of
    this fuzz as last-digit noise (`0.00708382` scaled by 100 is
    `0.7083820000000001`), the rest a percent style's default fraction maximum.
  - 2 are a compact value that rounds to zero under `signDisplay:'negative'`,
    which keeps its minus here (`-0`) and loses it in both references (`0`).
- **`formatToParts` itself has no open line on the page.** Every one of the
  2,538 lines whose options it can answer joins to `format()`, and every one of
  the 77 the suite pins is the browser's own.
