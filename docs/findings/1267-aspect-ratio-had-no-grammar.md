# Finding 1267 — `aspect-ratio` was a property with an initial value, a longhand in `all`, and no grammar

Phase 1248 gave `orphans`, `widows` and `tab-size` their grammars, and closed
by naming the same shape in `zoom` — which Phase 1259 (Wheatear) took. The next
one in that list was `aspect-ratio`: it is in `all_longhands()` and
`initial_value()` (`auto`), and it had **no entry in the grammar table**, so
every text was a declaration:

```
aspect-ratio: red         here "red"       Chromium 158 ""   (computed auto)
aspect-ratio: -1          here "-1"                   ""   (computed auto)
aspect-ratio: 16/           here "16/"                ""   (computed auto)
aspect-ratio: 50%          here "50%"                  ""   (computed auto)
aspect-ratio: 16 / 9 / 1   here "16 / 9 / 1"          ""   (computed auto)
aspect-ratio: 16/9         here "16/9"          "16 / 9"
aspect-ratio: calc(1 + 1)  here "calc(1 + 1)"   "calc(2) / 1"  (computed "2 / 1")
```

`CSS.supports('aspect-ratio', 'red')` said **true**, because the supports path
reads the same grammar — a second door onto the same hole.

## What the browser does

74 readings over five pages (`ar`, `ar2`, `ar3`, `ar4`, `ar5`), read whole in
Chromium 158.0.0 before any code was written (CSS Sizing 4 §5.1):

- **`aspect-ratio` is `auto || <ratio>`.** A `<ratio>` is one `<number>` or two
  with a `/` between them, and the browser writes it back with a space on each
  side of the `/`: `16/9` and `16 / 9` both read `y = "16 / 9"`. A single
  number takes a second side of its own — `1` reads `"1 / 1"`, `1.5` reads
  `"1.5 / 1"`, `0` reads `"0 / 1"` — and `1 / 0` is a ratio (`"1 / 0"`).
- **A number is the number it is**: `2.0` reads `"2 / 1"`, `1e3` reads
  `"1000 / 1"`, `03` reads `"3 / 1"`, `AUTO` reads `auto`.
- **`auto` is a component of its own and comes first**: `auto 16/9` and
  `16/9 auto` both read `"auto 16 / 9"`, `auto 2` reads `"auto 2 / 1"`, and
  `2 auto` reads `"auto 2 / 1"`. It stands apart from its ratio by whitespace:
  `auto/2` is no value at all.
- **Refused**: a negative number, a missing side (`16/`, `1 /`, `/ 2`), a third
  side (`16 / 9 / 1`), `auto` twice (`auto auto`), `auto` inside the ratio
  (`auto 16/9 auto`), a length (`16px`), a percentage (`50%`), a colour and a
  keyword.
- **A side may be a math function.** A static one is written back folded inside
  `calc(...)` — `min(16, 9)` reads `"calc(9) / 1"`, `calc(1 + 2)` reads
  `"calc(3) / 1"` — and the computed value resolves it: `calc(1.5) / calc(2)`
  reads `"calc(1.5) / calc(2)"` and computes `"1.5 / 2"`. A calculation that
  makes a length (`calc(1px)`) is no side, and neither is one whose operator has
  no space (`calc( 1+2 )`, CSS Values 4 §10.1).
- **A calculated side is kept whatever it makes, and the computed value floors
  it at zero**: `calc(-1)` reads `"calc(-1) / 1"` and computes `"0 / 1"`, where
  a plain `-1` is no declaration at all — the rule Phase 1248 found for
  `orphans` and `tab-size`, in a ratio.
- `CSS.supports` agrees with the grammar throughout: yes to `16/9` and
  `16/9 auto`, no to `red` and `-1`.

## What the engine does now

`src/js/DomStyleBindings.cpp`: a new `ValueKind::Ratio`, `aspect-ratio` named
with it, `normalize_ratio` reading `auto` before or after and writing it first,
and `ratio_computed_text` resolving each `calc()` in the computed value. The
same grammar serves `CSS.supports`, so it is false for `red` and `-1` now.

## What is left

- **A repeating fraction prints 17 digits where Chromium prints six.**
  `calc(16/9)` is `1.7777777777777777` here and `1.77778` there; so is
  `calc(1/3)`, in `aspect-ratio`, in `zoom` and in `z-index` — `calc_num_text`
  in `include/litebird/css/Calc.hpp` asks for the shortest text that round
  trips, where the browser writes six significant digits. A row of its own: it
  is every calculated number in the engine, not this property's.
- **`aspect-ratio` is not read by the layout.** No code outside this grammar,
  `all_longhands()` and `initial_value()` names it, so a box with a definite
  width and `aspect-ratio: 16/9` does not take the height the ratio gives it.
  That wants a measurement of its own — intrinsic sizing, `min-/max-`, a
  replaced element, and what the browser does when both sizes are definite.

Measured on `main` `aaa30ff` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`), the five pages as `/tmp/ar/ar*.js`.
**64 of the 74 readings differed on `main`; 9 differ with it — 7 of them only in
the digits of a repeating fraction, and 2 (`zoom` and `z-index` on the same
page) not this property at all.**
