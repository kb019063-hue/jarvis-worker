# `orphans`, `widows` and `tab-size` had an initial value and no grammar

Found by Phase 1248 on the row Phase 1237 left
(`docs/tasks/1237-a-calc-that-makes-an-integer.md`: "`orphans`, `widows` and the
other integer-valued properties this engine has no grammar entry for are not
`ValueKind::Integer` at all").

The grammar table decides what a declaration may hold, and a property it does
not name falls through to `canonicalize_css_value`, which keeps whatever it is
given. `orphans`, `widows` and `tab-size` each have an initial value — `2`, `2`
and `8` — and no entry, so **any text was a declaration**:

```
orphans: red          here "red"      Chromium 158 ""   (computed 2)
orphans: 0            here "0"                    ""   (computed 2)
orphans: 1.5          here "1.5"                  ""   (computed 2)
tab-size: -1          here "-1"                   ""   (computed 8)
orphans: calc(2 + 1)  here "calc(2 + 1)"  "calc(3)"   (computed 3)
```

**Mended in Phase 1248** ([phase](../phases/1248-orphans-widows-and-tab-size-get-their-grammars.md),
[finding](../findings/1248-three-properties-had-an-initial-value-and-no-grammar.md),
suite `tests/suites/1248-orphans-and-widows-are-integers-with-a-floor.cpp`), from
56 readings over five pages, all read whole in Chromium 158.0.0 first:

- `orphans` and `widows` are `<integer>` counts with a floor of one (CSS
  Fragmentation 3 §4.4 and §4.5): a literal below one, a fraction, a length, a
  colour, a keyword and two components are refused, and the property keeps its
  initial `2`; `+3` reads `3`.
- a calculation is the exception to the floor: it is kept whatever it makes
  (`calc(0)`, `calc(-1)`, `calc(0.5)` all read back) and the *computed* value is
  the integer it makes, rounded half up and floored at one (`calc(1.5)` is 2,
  `calc(2.5)` is 3, `calc(-1)` is 1);
- `tab-size` is a `<number> | <length>`, neither negative (CSS Text 3 §4.1): a
  bare number keeps its own text (`0` is `0`, not `0px`), a length resolves
  (`2em` computes `32px`), and a negative literal, a keyword and two components
  are refused;
- a calculation in a `tab-size` computes to what it makes, floored at zero
  (`calc(2 + 2)` is 4, `calc(-1)` is 0, `calc(-1px)` is `0px`), and one that
  mixes a number and a length (`calc(2 + 2px)`) is no tab size;
- an `<integer>` is a **token**: `2.0`, `2.00` and `1e3` are `<number>` tokens
  and no integer, so `z-index: 2.0`, `order: 1e3` and `column-count: 2.0` are
  refused — the three integer properties of Phase 1237 shared the defect — while
  `03` reads `3`.

46 of the 56 readings differed on `main`; none differ with the phase.

**Still open:**

- `zoom` has the same shape: a `<number>` or a `<percentage>` with no grammar
  entry, so `zoom: calc(1 + 0.5)` still reads back as written where Chromium 158
  folds it to `calc(1.5)`. `zoom: 50%`, `zoom: -1` and `zoom: red` are worth
  measuring first — the percentage half needs the number grammar `opacity` has.
- The other properties on this engine's initial-value list with no grammar
  entry (`counter-increment`, `quotes`, `will-change`, `contain`,
  `overflow-anchor`, `text-underline-position`, the `font-variant-*` family)
  are the same question one property at a time; each wants its own measurement,
  not a sweep.

## Files

`src/js/DomStyleBindings.cpp` (`property_rules()`, `ValueKind::Integer`,
`ValueKind::TabSize`, `computed_longhand`),
`tests/suites/1248-orphans-and-widows-are-integers-with-a-floor.cpp`

## Described in

CSS Fragmentation 3 §4.4 (`orphans`) and §4.5 (`widows`), CSS Text 3 §4.1
(`tab-size`), CSS Values 4 §4.1 (`<integer>` is a token); Chromium 158.0.0
through `tools/watch/chrome.sh`.

## Note

The pages are `/tmp/ow/ow.js`, `ow2.js`, `ow3.js`, `ow4.js` and `ow5.js`. The
cheapest useful measurement here was the last one: eight writes over the three
integer properties answered `2.0`, `2.00`, `1e3`, `03` in a single pass, and
that is what showed the token rule behind the fractions.
