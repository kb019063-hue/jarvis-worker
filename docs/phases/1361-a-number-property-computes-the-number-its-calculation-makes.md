# Phase 1361: a calculated number prints six significant digits — its computed value

Row `docs/tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md`
(row 126 of the table), failing
[finding 1361](../findings/1361-the-calculation-s-text-was-its-computed-value.md).
The first item of its `What is left`.

## What was wrong

Phase 1284 settled the *digits* of a calculated number and left the *shape*:
the computed value of a `<number>` property was still the text the calculation
was written in. `opacity: calc(1/3)` computed `calc(0.333333)` where Chromium
158 computes `0.333333`; `line-height: calc(1/3)` computed the text where the
browser computes `5.33333px`, because a number `line-height` is a length of the
element's own font size. `font-weight` had no fold at all and answered the
initial `400` to every calculation, where the browser clamps the number to
1..1000 and takes it down to a quarter step.

`zoom` (Phase 1259) and the two flex factors already folded; the shape of the
fix was there to copy in `resolved`.

## The measurements

One page, `/tmp/p128.html`, and one script, `/tmp/p128.js`: eighty-seven
readings — the declared text and the computed value of `opacity`, `line-height`
(at 16px and at 10px, and inherited), `font-weight`, `flex-grow`,
`flex-shrink`, `zoom`, `z-index`, `order`, `tab-size`, `column-count` and
`orphans`, each with a `calc()`, a `min()`/`max()`/`clamp()`, a percentage or a
plain number. Read whole in Chromium 158.0.0 through `tools/watch/chrome.sh`
before any code was written, and again with the change.

| page | readings | differ on `main` | differ with this |
| --- | ---: | ---: | ---: |
| `/tmp/p128` | 87 | 62 | 11 |
| `/tmp/p128b` | 35 | 20 | 8 |
| `/tmp/p128d` | 34 | 20 | 8 |
| | **156** | **102** | **27** |

`main` is `1c0aa93`, built with this phase's change and without it. **75 of the
102 were mended and none of the 156 was made worse**: the twenty-seven that
remain are a length divided by a length, the integer calculation above a
million, `order`'s own serialisation, the browser's two storage limits, the
quarter step taken on the declaration's six digits, and a length of a million
or more written without an exponent. Each is named in the finding.

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`normalize_value`, `ValueKind::Number`** — `opacity` takes a
   `<percentage>` as well as a `<number>` (CSS Color 4 §10.1), and the
   percentage is written as the hundredth it is: `opacity: 50%` reads back
   `0.5`, as the browser's declaration does. No other number property takes one.
2. **`resolved`, `opacity`** — the computed value is the number: a percentage
   a hundredth of itself, a calculation what it makes, the result clamped to
   the [0, 1] the property allows. `calc(1/3)` is `0.333333`, `calc(1e-7)` is
   `1e-07`, `calc(2)` and `1.5` are `1`, `calc(-1/3)` and `-0.5` are `0`.
3. **`resolved`, `font-weight`** — the computed value is the number, clamped to
   the 1..1000 of CSS Fonts 4 §5.2.1 and taken down to a quarter step.
   `calc(1/3)` is `1`, `calc(400.5)` is `400.5`, `calc(1e6)` and `calc(2000)`
   are `1000`, `calc(0)` is `1`, `1.4` is `1.25`, `999.999` is `999.75`. A
   keyword is still the walk's answer (`bold` is `700`, `bolder` steps).
4. **`resolved`, `line-height`** — a `min()`, `max()` or `clamp()` that reduces
   to a bare number, and a `calc()` that does, compute to the length that
   number makes of the element's own font size (CSS 2.1 §10.8.1), floored at
   zero. The product is taken at the *subject's* font size, because a number
   line-height is inherited as a number: a 32px parent with `calc(1/3)` is
   `10.6667px` and its 16px child `5.33333px`.

The declaration's text is untouched: `opacity: calc(1/3)` still reads back
`calc(0.333333)`, which is what the browser's declaration reads too.

## What is left

The row's second item, and the thirteen readings, are written out in the
finding. The row's own `What is left` now names only the integer calculation
above a million.

## Checks

- `make suite SUITE=tests/suites/1361-a-number-property-computes-the-number-its-calculation-makes.cpp`
  — passes; the same suite on `main` (`1c0aa93`, the file as it stands there,
  built again) fails in its first block, the `opacity` readings.
- `make -j2 test` — **1196/1196** suites pass, the new one included, and the
  cross-origin suite 114/114.
- `make diff-computed` — 200 cases, 2646 graded answers, **0 disagreements**,
  ledger empty.
- `make diff-style-api` — 200 cases, 4340 graded answers, **0 disagreements**,
  ledger empty.
- `make diff-declarations` — 200 cases, 5930 graded answers, **0
  disagreements**, ledger empty.
