# Finding 1259 — the zoom slot had no grammar

`zoom` had an entry in this engine's initial values (`1`) and in its longhand
list — `el.style.zoom` and `getComputedStyle(el).zoom` both answer — and no
entry in the grammar table of `src/js/DomStyleBindings.cpp`. A property with no
entry falls through to `canonicalize_css_value`, which keeps whatever it is
given, so **every text was a declaration** and the computed value was the text:

```
zoom: red             here: "red"            Chromium 158: ""      (computed 1)
zoom: -1              here: "-1"                           ""      (computed 1)
zoom: 1px             here: "1px"                          ""      (computed 1)
zoom: 1 2             here: "1 2"                          ""      (computed 1)
zoom: 0               here: "0"        computed "0"        "0"     (computed 1)
zoom: 50%             here: "50%"      computed "50%"      "50%"   (computed 0.5)
zoom: calc(1 + 0.5)   here: "calc(1 + 0.5)"  computed the same text
                                                       "calc(1.5)" (computed 1.5)
```

Phase 1248 found this while giving `orphans`, `widows` and `tab-size` their
grammars and left it as the row's first open item; it is the same defect, one
property further along. `CSS.supports('zoom', 'red')` answered `true` for the
same reason — it asks this table.

## What the browser does

95 readings over four pages (`zm`, `zm2`, `zm3`, `zm4`), read whole in Chromium
158.0.0 through `tools/watch/chrome.sh` before any code was written:

- **`zoom` is `<number [0,∞]> | <percentage [0,∞]> | normal`** (CSS Viewport 1
  §5.3). A number is the number it makes (`1e3` is `1000`, `2.0` is `2`, `03`
  is `3`, `.5` is `0.5`, `+2` is `2`, `.5e1` is `5`, `-0` is `0`); a percentage
  keeps its own text and computes a hundredth of itself (`50%` is `50%` and
  `0.5`); `normal` reads back lowercased and computes `1`. Neither a number
  nor a percentage may be negative, and a colour, a length, two components and
  any other keyword are refused.
- **The computed value floors at one.** `0`, `0%`, `-0`, `calc(0)`, `calc(0%)`,
  `calc(-1)`, `calc(-0.5)` and `calc(-2)` all compute `1`; `0.0001`, `0.5` and
  `calc(0.5)` stay themselves. The declared text is not the computed value
  here: `0` still reads `0` and `calc(-1)` still reads `calc(-1)`.
- **A calculation folds inside `calc(...)`**, as it does in an integer slot
  (Phase 1237): one that makes a number reads `calc(1.5)`, `calc(6)`,
  `calc(0.5)`, `calc(1000)`, and a `min()`/`max()` reads `calc(2)`; one that
  makes a percentage reads `calc(75%)`, `calc(100%)`, `calc(2%)`. `calc(-0)` is
  written `calc(0)`.
- **A calculation of no type is no declaration**, not a value invalid at
  computed-value time: `calc(1 + 50%)` — a number and a percentage added — is
  refused, and so is `calc(1 + 1)px`, `calc( 1+2 )` (no space around the `+`)
  and `calc(1 + 1) 2`. One that makes a length, `calc(1px)`, is refused too.
- **A calculation waiting on a `var()`** keeps its text and takes the initial
  value; once the custom property is set the computed value is what the
  substitution makes (`var(--z)` computes `1`, and `3` with `--z: 3`).

## What the engine does now

`src/js/DomStyleBindings.cpp`:

- `property_rules()` gives `zoom` a new `ValueKind::Zoom`.
- The `Zoom` case reads `<number> | <percentage> | normal`, refuses a negative
  number or percentage, refuses a value that is not finite, and folds a
  calculation: one whose type mask (`litebird::calc_detail::type_mask`) is a
  number reads `calc(<n>)`, one whose mask is a percentage reads
  `calc(<n>%)`, and a mask of no type — a sum of the two, `calc(1 + 50%)` — or
  a length is refused. A calculation waiting on a `var()` or an `env()` keeps
  its text.
- `computed_longhand` answers the number: `normal` is one, a percentage a
  hundredth of itself, a calculation what it makes, and a zoom of zero or less
  is one. A calculation it cannot resolve takes the initial value.

## What is left

Six of the ninety-five readings still answer differently, and the box does not
move; each was measured and is named in the phase:

- a length divided by a length (`calc(2px / 1em)`, `calc(2px / 1px)`) is a
  number in Chromium and is refused here — the calculator has no quotient of
  two lengths, which is why `line-height: calc(10px / 2em)` keeps its text too;
- `1e400`, `calc(1e400)` and `calc(1/0)` are kept by Chromium (`3.40282e+38`
  and `infinity`) and refused here: an infinite zoom has no number this engine
  writes;
- `calc(2147483648)` is Chromium's `calc(2.14748e+09)` and this engine's
  `calc(2147483648)` — the number formatting Phase 1237 recorded;
- `zoom` still does not scale the box: `zoom: 2` on a 100 by 20 box is 200 by
  40 in Chromium here 100 by 20. That is the layout half, and a row of its own.

Measured on `main` `aaa30ff` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the pages are `/tmp/zm/page.html` and
`page2.html` with `/tmp/zm/zm.js`, `zm2.js`, `zm3.js` and `zm4.js`. **76 of the
95 readings differed on `main`; 7 differ with it**, the six named above and the
box.
