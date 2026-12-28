# Finding 1248 — three properties had an initial value and no grammar

`orphans`, `widows` and `tab-size` each have an entry in this engine's initial
values — `2`, `2` and `8` — and none in its grammar table. A property with no
entry falls through to `canonicalize_css_value`, which keeps whatever it is
given, so **every text was a declaration**:

```
orphans: red      here: "red"    Chromium 158: ""   (computed 2)
orphans: 0        here: "0"                     ""   (computed 2)
orphans: 1.5      here: "1.5"                   ""   (computed 2)
tab-size: -1      here: "-1"                    ""   (computed 8)
tab-size: normal  here: "normal"                ""   (computed 8)
orphans: calc(2 + 1)  here: "calc(2 + 1)"      "calc(3)"  (computed 3)
```

The third line is the one that was costing real answers: a `calc()` in any of
the three was never folded, and its computed value was the text.

## What the browser does

56 readings over five pages (`ow`, `ow2`, `ow3`, `ow4`, `ow5`), read whole in
Chromium 158.0.0 before any code was written:

- **`orphans` and `widows` are `<integer>` counts with a floor of one** (CSS
  Fragmentation 3 §4.4 and §4.5). A literal below one, a fraction, a length, a
  colour, a keyword and two components are all refused, and the property keeps
  its initial `2`. `+3` is an integer token and reads `3`.
- **A calculation is the exception to the floor**: it is kept whatever it makes
  (`calc(0)`, `calc(-1)`, `calc(0.5)` all read back as written) and the
  *computed* value is the integer it makes, rounded half up and floored at one —
  `calc(1.5)` is 2, `calc(2.5)` is 3, `calc(-1)` is 1.
- **`tab-size` is a `<number> | <length>`, neither negative** (CSS Text 3 §4.1).
  A bare number keeps its own text — `0` is `0`, not the `0px` a length
  property writes — a length is canonicalised and resolves as any length does
  (`2em` computes `32px`), and a negative literal, a keyword and two components
  are refused.
- **A calculation in a `tab-size` computes to what it makes, floored at zero**:
  `calc(2 + 2)` is `4`, `calc(2.5)` is `2.5`, `calc(-1)` is `0`, `calc(10px)` is
  `10px`, `calc(-1px)` is `0px`, and `calc(2 + 2px)` — a number plus a length —
  is no tab size at all.
- **`<integer>` is a token, not a number with no fraction.** `2.0`, `2.00` and
  `1e3` are `<number>` tokens and no integer, so `orphans: 2.0`, `z-index: 2.0`
  and `column-count: 1e3` are refused; `03` is an integer token and reads `3`.
  This engine read all of them as 2, 2 and 1000 — the three integer properties
  Phase 1237 gave a grammar shared the defect.

## What the engine does now

`src/js/DomStyleBindings.cpp`:

- `property_rules()` gains `orphans` and `widows` as `ValueKind::Integer` and
  `tab-size` as a new `ValueKind::TabSize`.
- The `Integer` case refuses a plain value below one for those two properties
  and refuses a text that is not an integer *token* (a sign and digits, nothing
  else) — the token rule applies to `z-index`, `order` and `column-count` too.
- The `TabSize` case takes a bare non-negative number as its own text, a length
  as a length, and a `calc()` as the number or the length it makes; a mixed sum
  is refused.
- `computed_longhand` floors a line count at one and a `tab-size` at zero,
  keeping the declared `calc()` and answering what it makes.

## What is left

- `zoom` is the same shape and was not taken here: it is a `<number>` or a
  `<percentage>` with no grammar entry, so `zoom: calc(1 + 0.5)` still reads
  back as written where Chromium folds it to `calc(1.5)` (and `zoom: 50%`,
  `zoom: -1`, `zoom: red` are worth measuring).

Measured on `main` `66cf073` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the five pages are `/tmp/ow/ow.js`,
`ow2.js`, `ow3.js`, `ow4.js` and `ow5.js`. **46 of the 56 readings differed on
`main`; none differ with it.**
