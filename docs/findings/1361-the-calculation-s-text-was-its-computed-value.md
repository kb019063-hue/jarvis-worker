# Finding 1361 — the calculation's text was its computed value

A `<number>` property's computed value is **the number its calculation makes**
(CSS Values 4 §10.1: a math function resolves at computed-value time). This
engine kept the calculation's text, which a script reads back as the text:

```
opacity: calc(1/3)      here "calc(0.333333)"   Chromium 158 "0.333333"
opacity: calc(1/7)      here "calc(0.142857)"               "0.142857"
opacity: calc(-1/3)     here "calc(-0.333333)"              "0"
opacity: 50%            here "50"                           "0.5"
line-height: calc(1/3)  here "calc(0.333333)"               "5.33333px"
line-height: calc(2)    here "calc(2)"                      "32px"
line-height: min(1, 2)  here "calc(1)"                      "16px"
font-weight: calc(1/3)  here "400"                          "1"
font-weight: 1.4        here "1.4"                          "1.25"
font-weight: 999.999    here "999.999"                      "999.75"
```

`zoom` and the two flex factors were already right — Phase 1259 folded `zoom`
and an earlier phase folded `flex-grow`/`flex-shrink`, both in `resolved`
(`src/js/DomStyleBindings.cpp`). `opacity`, `line-height` and `font-weight`
had no fold of their own, and `font-weight` had more than a fold missing: its
1..1000 range and its quarter step were applied nowhere on the read path.

Phase 1284 left this as the first item of the row's `What is left`, after the
digits themselves were settled. The row is
`docs/tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md`
(row 126 of the table); the phase is
[1361](../phases/1361-a-number-property-computes-the-number-its-calculation-makes.md).

## What the browser does

Eighty-seven readings of one page (`/tmp/p128`), read whole in Chromium 158.0.0
through `tools/watch/chrome.sh` before any code was written and again after:

- **`opacity` computes to its number**, clamped to the [0, 1] the property
  allows. A percentage is a hundredth of itself, in the declaration as well:
  `opacity: 50%` reads back `0.5` and computes `0.5`. A calculation is what it
  makes: `calc(1/3)` is `0.333333`, `calc(1e-7)` is `1e-07`, `calc(2)` is `1`,
  `calc(-1/3)` and `-0.5` are `0`.
- **A `line-height` that a calculation reduces to a bare number computes to a
  length**: the number of the element's own font size (CSS 2.1 §10.8.1).
  `calc(1/3)` at 16px is `5.33333px` and at 10px `3.33333px`; `calc(2)` is
  `32px` and `20px`; `calc(-1/3)` is `0px`; `calc(1e-7)` is `1.6e-06px`. A
  `min()`, `max()` or `clamp()` that reduces to a number does the same:
  `min(1, 2)` is `16px`, `max(1, 2)` is `32px`, `clamp(0.5, 1, 2)` is `16px`.
  A number line-height is inherited as a number, so the recipient's own font
  size is the basis: a 32px parent with `calc(1/3)` is `10.6667px` and its 16px
  child `5.33333px`.
- **`font-weight` computes to its number**, clamped to 1..1000 (CSS Fonts 4
  §5.2.1) and taken **down to a quarter step**: `calc(1/3)` is `1`,
  `calc(400.5)` is `400.5`, `calc(1e6)` is `1000`, `calc(0)` is `1`,
  `calc(2000)` is `1000`, `1.4` is `1.25`, `1.375` is `1.25`, `1.625` is `1.5`,
  `1.9999` is `1.75`, `999.999` is `999.75`, `999.99` is `999.75`,
  `1000.5` is `1000`. A plain number outside 1..1000 is no declaration at all
  (`font-weight: 0.4` and `1000.5` read `style=""` and compute `400`), while a
  calculation is resolved first and then clamped.

## What the engine does now

- `normalize_value`'s `ValueKind::Number` writes an `opacity` percentage as the
  hundredth it is, so `opacity: 50%` reads back `0.5` as the browser's
  declaration does.
- `resolved` folds `opacity` to its number, clamped to [0, 1].
- `resolved` folds `font-weight` to its number, clamped to 1..1000 and taken
  down to a quarter step; a keyword still takes the walk's answer.
- `resolved` folds a `line-height` that a `min()`/`max()`/`clamp()` or a
  `calc()` reduces to a bare number into the length that number makes of the
  element's own font size, floored at zero.

## What is left

Thirteen of the eighty-seven readings still answer differently, and none is
this rule's:

- **A calculation that is a number because a length is divided by a length**
  keeps its text: `opacity: calc(0.5px / 1px)` computes `0.5` in the browser and
  the text here, and `line-height: calc(10px / 2em)` computes `5px` at 10px and
  the text here. The evaluator refuses a length over a length (it is how a
  width refuses it too), so this is the evaluator's business and not a fold's.
- **An integer calculation above a million** keeps its own digits in the
  declaration, where the browser writes six: `z-index: calc(1234567)` reads
  `calc(1234567)` here and `calc(1.23457e+06)` there, while the computed value
  is `1234567` in both. The browser writes six digits *and* computes the exact
  integer, a pair a folded text cannot hold; the computed value is the one this
  engine keeps right. The row's second item.
- **`order`'s computed value** is a number in the browser and an integer here:
  `order: calc(1234567)` computes `1.23457e+06` there and `1234567` here, where
  `z-index: calc(1234567)` computes `1234567` in both. A property's own
  serialisation, not this rule.
- **`column-count` and `orphans` above their storage** compute `65535` and
  `32767` in the browser (a `uint16` and an `int16`), not the standard's
  values. Not copied.
- **A plain `font-weight` outside 1..1000** is now refused at parse time, as
  the browser refuses it (`font-weight: 0.4` reads `""` and computes `400`), but
  the **quarter step is taken on the six digits the declaration writes**, where
  the browser takes it on the number the grammar parsed: `font-weight:
  1.4999999` reads `1.5` in both and computes `1.25` there, `1.5` here;
  `1.9999999` computes `1.75` there, `2` here; `999.9995` computes `999.75`
  there, `1000` here. Thirteen readings of the `fw` probes, every one within
  1e-6 of a quarter step. The declaration's text has already lost the digits,
  so the fold wants the number as it was written — the same cause as the
  browser's 1/64 px quantisation of a used length, and Phase 1284's
  `margin-top: 999999.5px`.
- **A length of a million or more** is written `1000000px` here and `1e+06px`
  in the browser (`px_text`'s own rule), so `line-height: calc(1e6)` at 10px
  computes `10000000px` here and `1e+07px` there.

Measured on `main` `1c0aa93` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the page is `/tmp/p128.html` and the
script `/tmp/p128.js`. **62 of the 87 readings differed on `main`; 11 differ
with it, and none is a reading `main` had right.** A second page,
`/tmp/p128b.html` with `/tmp/p128b.js`, holds 35 more readings (length slots
at a million, `stroke-width`, `tab-size`, `border-spacing`, the other number
properties): 20 differed on `main`, 8 differ with this, and none is new. A
third, `/tmp/p128d.html` with `/tmp/p128d.js`, holds 34 more: the same eight
causes.
