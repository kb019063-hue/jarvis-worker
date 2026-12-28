# Finding 1311: `Intl` was not a name a script knew

**Date:** 2026-12-21
**Phase:** [`1311`](../phases/1311-intl-answers-a-number-the-way-the-browser-does.md)

`globalThis.Intl` did not exist in this engine. Not "was incomplete", not "had
no data": `typeof Intl` answered `undefined`, and every page that formats a
number the way people read it — `new Intl.NumberFormat('en-US').format(n)` —
threw `TypeError` on the property read. The cascade of that absence is easy to
miss because the engine does print numbers: `Number.prototype.toLocaleString`
existed and answered English-shaped text of its own, so a page that took that
door looked fine, and a page that took the standard's constructor did not
render a price at all.

## Why nothing had caught it

The corpora this repository runs cannot see the gap:

- **test262**: `make test262` runs twenty-one directories of the ECMA-262
  suite. `Intl` lives in `intl402`, a separate suite that is not vendored, so
  the number of failing cases was zero and the surface was absent.
- **The DOM corpus** is recorded from jsdom, which has no `Intl` either, so a
  difference could not appear there.
- **The WPT directories vendored** here (`dom/nodes`, `domparsing`, `encoding`,
  `css-flexbox`, `css-grid`, the CSSOM set) ask the DOM, not the number
  formatting of a locale.
- **The reftests** are font-independent and do not print grouped numbers.

So the honest measure is not a score that moved; it is a page that could not
print `$1,234.50`, and now can.

## What was measured

Every expected string in
[`tests/suites/1311-intl-numberformat.cpp`](../../tests/suites/1311-intl-numberformat.cpp)
was read out of **Node v22.22.3**, whose `Intl` is ICU with CLDR data, one
value at a time, and written into the suite with the four invisible characters
escaped (`U+00A0` before a currency code and before a French or German `%`,
`U+202F` between French thousands, `U+00A0` before a French euro). The four
patterns, the three styles, the digits and grouping, the sign of `-0`, NaN and
the two infinities, the six errors the standard names, and the shape of
`resolvedOptions` are all held to that reference.

Two answers are worth naming because they are where a hand-rolled formatter
goes wrong:

- `1.005` at two fraction digits is **`1.01`**, not `1.00`: CLDR rounds the
  **shortest decimal the `double` reads back as**, which is `1.005`, and
  `printf("%.2f")` rounds the stored value, which is a hair below the tie.
- `1234.5` in `en-GB` with `currency: "USD"` is **`US$1,234.50`**, not
  `$1,234.50`: the symbol is a locale's, not a currency's.

## What this finding does not claim

That `Intl` is done. It is four patterns and one constructor out of ten; the
rest — `DateTimeFormat` first among them — is
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
There is also no CLDR data in the tree: the four patterns are written in the
source where a reader can check them, and they do not travel to a fifth locale
without someone measuring it against the reference the way these four were.
