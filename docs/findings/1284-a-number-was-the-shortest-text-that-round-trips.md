# Finding 1284 — a number was the shortest text that round trips

Two functions write every number this engine puts in CSS text: `calc_num_text`
in `include/litebird/css/Calc.hpp`, which writes the number a calculation folds
to, and `format_number` in `src/js/DomStyleBindings.cpp`, which writes the
number inside a plain declaration. Both wrote **the shortest text that round
trips** — a good rule for a program writing a number for itself, and the wrong
one for CSSOM, whose rule is six significant digits:

```
calc(1/3)                here calc(0.3333333333333333)   Chromium 158 calc(0.333333)
calc(2/3)                here calc(0.6666666666666666)   calc(0.666667)
calc(1/7)                here calc(0.14285714285714285)  calc(0.142857)
calc(100/3)              here calc(33.33333333333333)    calc(33.3333)
calc(1234567)            here calc(1234567)              calc(1.23457e+06)
calc(0.000001)           here calc(1e-06)               calc(1e-06)
opacity: 0.123456789     here 0.123456789                0.123457
width: 33.3333333px      here 33.3333333px               33.3333px
width: calc(1px/3)       here calc(0.3333333333333333px) calc(0.333333px)
```

Phase 1267 found it while giving `aspect-ratio` its grammar and left it as a row
of its own, because it is not that property's: it is every number the engine
writes, in the declaration, in the fold, and in a value read back.

## What the browser does

74 readings over four pages (`nf`, `nf2`, `nf3`, `nf4`), read whole in Chromium
158.0.0 through `tools/watch/chrome.sh` before any code was written:

- **A `<number>` is written to six significant digits**, with an exponent once
  the value needs one: `0.123456789` is `0.123457`, `1.23456789` is `1.23457`,
  `0.00001` and `1e-7` are `1e-05` and `1e-07`, `0.0001` stays `0.0001`, and
  `1234567` is `1.23457e+06` where `123456` stays `123456`. It rounds the sixth
  digit: `123456.5` is `123456`, `999999.5` is `1e+06`. A zero has no sign:
  `-0px` is `0px` and `calc(-0)` is `calc(0)`.
- **An `<integer>` keeps its digits.** `z-index: 1234567` reads `1234567` and
  computes `1234567`, `1000000` reads `1000000`; the same value in `tab-size`,
  a `<number>`, reads `1.23457e+06`.
- **A calculation in an integer slot** keeps a number's six digits in the
  declaration and computes the integer it makes, half up: `calc(1/3)` is
  `calc(0.333333)` computing `0`, `calc(2/3)` is `calc(0.666667)` computing
  `1`, `calc(10/4)` is `calc(2.5)` computing `3`, `calc(1/8)` is `calc(0.125)`
  computing `0`.
- **Every other slot follows the number rule**: a length and a percentage
  (`calc(1px/3)` is `calc(0.333333px)`, `33.3333333px` is `33.3333px`,
  `0.1234567%` is `0.123457%`), a ratio (`calc(1/3)` in `aspect-ratio` is
  `calc(0.333333) / 1`), and a computed number (`zoom: calc(1/3)` computes
  `0.333333`, `zoom: calc(2147483648)` computes `2.14748e+09`).

## What the engine does now

- `calc_num_text` writes `%.6g`, a negative zero written `0`.
- `format_number` writes the same.
- `calc_integer_text` is new and writes an integer's own digits (`%.0f`); it is
  used for an integer token in a declaration and for the integer a calculation
  computes to, so the computed value is the integer the calculation made and
  not the six digits the declaration's text carries.
- The `<integer>` case's calculation keeps a fraction's six digits
  (`calc(1/3)`) and an integer's own digits (`calc(123456)`).

## What is left

Twenty-eight of the seventy-four readings still answer differently, and none is
this rule's: nine are the browser's 1/64 px quantisation of a used length (and
one, `margin-top: 999999.5px`, a half pixel the six-digit text loses when the
layout reads it back — the one reading this phase made worse); eight are a
`<number>` property's computed value, which should be the number and is the
calculation's text (`opacity: calc(1/3)`, `line-height: calc(1/3)`), a row of
its own; four are integer calculations above a million, whose text the browser
writes six digits wide and whose computed value a folded text cannot then hold;
one is `z-index: 2147483648`, which the browser clamps at parse time and this
engine only clamps in the computed value; three are the browser's own storage
limits (`column-count` 65535, `orphans` 32767), which are not the standard's;
one is a negative used width computing to the containing block's width; and one
is a length calculation kept as written because the folded sum refuses a
coefficient an exponent would write. Each is itemised in the phase.

Measured on `main` `b449249` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the page is `/tmp/nf/page.html`, the
scripts `nf.js`, `nf2.js`, `nf3.js` and `nf4.js`. **53 of the 74 readings
differed on `main`; 28 differ with it.**
