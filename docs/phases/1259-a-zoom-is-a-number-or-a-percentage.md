# Phase 1259: `zoom` gets its grammar and its computed value

Row `docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md`, the one
it left open — "`zoom` is a `<number>` or a `<percentage>` with no grammar entry
either, so `zoom: calc(1 + 0.5)` still reads back as written where Chromium
folds it to `calc(1.5)`". [Finding 1259](../findings/1259-the-zoom-slot-had-no-grammar.md).

## What was wrong

The grammar table in `src/js/DomStyleBindings.cpp` decides what a declaration's
value may be, and a property it does not name falls through to
`canonicalize_css_value`, which keeps whatever it is given. `zoom` is in the
engine's initial-value list (`1`) and in its longhand list — `el.style.zoom`
answers, `getComputedStyle(el).zoom` answers — and in no rule at all, so **any
text was a declaration**:

```
zoom: red             here "red"            Chromium 158 ""      (computed 1)
zoom: -1              here "-1"                            ""      (computed 1)
zoom: 1px             here "1px"                           ""      (computed 1)
zoom: 1 2             here "1 2"                           ""      (computed 1)
zoom: 0               here "0"        computed "0"         "0"     (computed 1)
zoom: 50%             here "50%"      computed "50%"       "50%"   (computed 0.5)
zoom: calc(1 + 0.5)   here "calc(1 + 0.5)"  computed the same text
                                                       "calc(1.5)"  (computed 1.5)
```

The computed value was the declared text, so a page that wrote a percentage
read a percentage back where a browser reads a number, and a calculation was
never folded. `CSS.supports('zoom', 'red')` was `true` for the same reason.

## The measurements

Four pages, read whole in Chromium 158.0.0 through `tools/watch/chrome.sh`
before any code was written and again after; every line is a pair, the
declared text and the computed value.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `zm` | a number, a percentage, `normal`, the refusals, the fold (and the box, below) | 34 | 24 | 2 |
| `zm2` | the folds that make a percentage, `+2`, `.5e1`, `-0`, `calc(0)`, `calc(-0)` | 27 | 24 | 0 |
| `zm4` | a length divided by a length, `1e400`, `calc(1/0)`, `!important`, `cssText`, `removeProperty`, `CSS.supports` | 29 | 25 | 5 |
| `zm3` | a stylesheet's rule read off three elements | 5 | 3 | 0 |
| | | **95** | **76** | **7** |

`main` here is `aaa30ff` with this phase's build and without it; the scripts are
`/tmp/zm/zm.js`, `zm2.js`, `zm3.js` and `zm4.js`, the pages `page.html` and
`page2.html`.

What the browser does, which is now what the engine does:

- **A number is the number it makes.** `1e3` reads `1000`, `2.0` reads `2`,
  `03` reads `3`, `.5` reads `0.5`, `+2` reads `2`, `.5e1` reads `5`, and a
  `-0` reads `0`. A negative number is no zoom.
- **A percentage keeps its own text and computes a hundredth of itself.**
  `50%` reads `50%` and computes `0.5`; `150%` computes `1.5`, `50.5%` computes
  `0.505`, `0.5%` computes `0.005`. A negative percentage is no zoom.
- **`normal` is the one keyword**, written back lowercased whatever its case,
  and it computes `1`.
- **The computed value floors at one**: `0`, `0%`, `-0`, `calc(0)`, `calc(0%)`,
  `calc(-1)`, `calc(-0.5)` and `calc(-2)` all compute `1`, where `0.0001`,
  `0.5` and `calc(0.5)` stay themselves. The declared text keeps what it was
  given (`0` reads `0`, `calc(-1)` reads `calc(-1)`).
- **A calculation folds inside `calc(...)`**: one that makes a number reads
  `calc(1.5)`, `calc(6)`, `calc(0.5)` or — from a `min()` or `max()` —
  `calc(2)`; one that makes a percentage reads `calc(75%)`, `calc(100%)`,
  `calc(2%)`. `calc(-0)` is written `calc(0)`.
- **A calculation of no type is no zoom**: `calc(1 + 50%)`, a number and a
  percentage added, is refused at parse time and not kept as invalid at
  computed-value time. So is one that makes a length (`calc(1px)`,
  `calc(1 + 1)px`), one with no space around its `+` (`calc( 1+2 )`), and one
  that is not a value at all (`calc(1 + 1) 2`).
- **A calculation waiting on a custom property** keeps its text and computes
  the initial value; once the property is set it computes what the
  substitution makes (`var(--z)` is `1`, and `3` with `--z: 3`).

## What changed

`src/js/DomStyleBindings.cpp`:

1. `property_rules()` names `zoom` as a new `ValueKind::Zoom`.
2. That case takes `<number [0,∞]> | <percentage [0,∞]> | normal` (CSS Viewport
   1 §5.3), writes a number or a percentage as the number or percentage it
   makes, keeps a calculation folded and refuses one of no type, one that makes
   a length and one that is not finite.
3. `computed_longhand` answers the number — `normal` is one, a percentage a
   hundredth, a calculation what it makes — and floors it at one.

`CSS.supports('zoom', …)` asks the same table, so it went from `true` for every
text to the browser's answers without an edit of its own.

## What is left

Six of the ninety-five readings are answers this engine still gives
differently, and one is not a reading of the grammar at all. Each was measured
and is named here rather than mended in passing:

- **`calc(2px / 1em)` and `calc(2px / 1px)`** are a number in Chromium (0.125
  and 2) and are refused here. The calculator has no quotient of two lengths;
  `line-height: calc(10px / 2em)`, which is the same number, keeps its text in
  this engine for the same reason.
- **`1e400` and `calc(1e400)`** are clamped to the largest float by Chromium
  (`3.40282e+38`, six significant digits and an exponent) and are refused here:
  an infinite zoom has no number this engine writes.
- **`calc(1/0)`** reads `calc(infinity)` in Chromium (CSS Values 4 §10.9 has
  `infinity` as a value) and is refused here, for the same reason.
- **`calc(2147483648)`** is written `calc(2.14748e+09)` by Chromium and
  `calc(2147483648)` here — the number formatting Phase 1237 recorded for
  `z-index`, which nobody is held to.
- **`zoom` does not scale the box.** `zoom: 2` on a 100 by 20 box paints
  200 by 40 in Chromium and 100 by 20 here: this phase mends the declaration
  and the computed value, and the layout half is a row of its own.

## Checks

- `make suite SUITE=tests/suites/1259-a-zoom-is-a-number-or-a-percentage.cpp` —
  passes; the same suite on `main` (`aaa30ff` with `src/js/DomStyleBindings.cpp`
  as it stands there, built again) fails in its first block.
- `make -j2 test` — every suite passes, the new one included.
- `make -j2 diff-computed`, `diff-declarations`, `diff-style-api` — no ledger
  grew.
