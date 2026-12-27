# Phase 1475: a length divided by a length is a number

Row `docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md`, its open
line "A length divided by a length (`zoom: calc(2px / 1em)`) is a number in both
references and is refused here, as `line-height` refuses it: the calculator has
no quotient of two lengths" — [finding 1475](../findings/1475-the-calculator-had-no-quotient.md).

## What was wrong

Two defects with one cause. The calculator's type system counted *factors*
rather than dimensioned *counts*, so a product with a dimensioned divisor had no
type at all and every declaration holding one was refused:

```
z-index: calc(2px / 1px)   ""   computed auto     Chromium 158 keeps it, computes 2
zoom:    calc(2px / 1em)   ""                     Chromium 158 keeps it, computes 0.125
```

And where the resolver's own lexer read the division, it wrote the ratio out as
a length in px, so a ratio became a box:

```
width: calc(4px / 2px)   laid out 2px wide        Chromium 158: no declaration, width auto
width: calc(1em / 1px)   laid out 16px wide       Chromium 158: no declaration
```

## The measurements

Five pages read whole in Chromium 158.0.0 through `tools/watch/chrome.sh`
before any code was written, each line a pair — the declared text and the
computed value — and read again in this engine after the change.

| page | what it asks | readings | differ from the browser |
| --- | --- | ---: | ---: |
| `q` | the six slots that take a quotient, and the shapes they refuse | 19 | 0 (`2` boundaries below) |
| `r` | `line-height`, `width`, `font-size`, `opacity` beside one division | 6 | 1 (the parentheses) |
| `s` | 34 writes over `z-index`, `zoom`, `opacity`, `orphans`, `tab-size`, `line-height`, `width`, `height`, `max-width` | 34 | 4 |
| `u` | a dimension multiplied back on: `calc(2px / 1em * 1px)` and its neighbours | 7 | 4 (all parentheses) |
| `v` | the resolver's own lexer, against shapes it refuses | 9 | 0 |
| | | **75** | **5** |

The five are named and pinned in the suite: a number factor not folded into the
dimension, the browser's parentheses around a product inside a sum (two lines),
and the two shapes a divisor of zero makes (`infinity`, and the clamp of it).
Every computed *value* agrees but for the two infinity lines.

Before the change, on `main`: the 19 reads of `q` were all refused (`""` and the
initial value), `line-height: calc(1em / 1px)` and `width: calc(1em / 2em)` were
refused or laid out as a length, and `width: calc(1em / 1px)` laid the box out
16px wide where the browser keeps `auto`.

## What changed

- `include/litebird/css/Calc.hpp` — `calc_detail::type_mask`'s `Product` case is
  a count of dimensioned factors per family (length-percentage, time, angle),
  the divisors negative: one more in the numerator is that type, an equal count
  is a number, anything else is no value. `calc_classify` asks it for a product.
  The evaluator reads a dimensioned divisor as a magnitude and asks the count
  which kind the result is; `has_dimension_quotient` names the shape whose text
  is kept, and `canonicalize_calc_folded` refuses to fold it.
- `src/css/StyleResolver.cpp` — `resolve_calc_functions` refuses a calculation
  with no length part in a length's place, and asks the typed evaluator when its
  own lexer refuses a shape the calculator reads.
- `src/js/DomStyleBindings.cpp` — five slots keep the division as written and
  compute the ratio; the `<integer>` computed-value path also reads a bare
  `min()`/`max()`.

`make -j2 suite SUITE=tests/suites/1475-a-length-divided-by-a-length-is-a-number.cpp`
passes; `make -j2 test` passes all 1,268 suites, and the cross-origin checks
114 with no failure; `check_docs.py`, `check_numbers.py`, `check_suites.py`,
`gate.py --self-test` and `check_pr.py --self-test` are clean.

## What this does not do

- A nested product's own type is not counted back into its parent's
  (`calc((2px * 1px) / 1em)` is refused here, read by the browser).
- A time or an angle divided by another of its family is a number in
  `type_mask`, but the evaluator still writes lengths only; nothing measured
  asks for the other two.
- The rest of the row stays open: the properties with an initial value and no
  grammar entry (`counter-increment`, `quotes`, `will-change`, `contain`,
  `overflow-anchor`, `text-underline-position`, the `font-variant-*` family) are
  the same question one property at a time.
