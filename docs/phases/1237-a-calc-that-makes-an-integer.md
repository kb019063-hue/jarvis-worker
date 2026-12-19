# Phase 1237: A `calc()` that makes an integer

Row `docs/tasks/1237-a-calc-that-makes-an-integer.md` (found while working the `calc()` row, struck in Phase 1219), [finding 1237](../findings/1237-the-integer-slot-refused-the-whole-declaration.md).

## What was wrong

`z-index`, `order` and `column-count` are `<integer>` properties, and the
grammar table's `ValueKind::Integer` took a plain integer and nothing else. So a
math function was not an unfolded value there — it was **no declaration**:

```
z-index: calc(1 + 2)   element.style.zIndex ""      computed "auto"
                       Chromium 158         "calc(3)"          "3"
```

CSS Values 4 §10.1 lets a math function stand wherever a number or an integer
may, and resolves an `<integer>` at computed-value time. The engine never got
that far: the value failed the declaration's grammar, so nothing downstream —
no fold, no rounding, no layout — ever saw it.

## The measurements

Four pages, read whole in Chromium 158 through `tools/watch/chrome.sh` before
any code was written and again after. Every line is a pair, the declared text
and the computed value.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `cz` | a static `calc()`/`min()`/`max()`/`clamp()`, the refusals, `!important`, the camelCase door, a stylesheet's rule | 23 | 20 | 0 |
| `cz2` | a calculation waiting on `var()`/`env()`, an upper-case `CALC()`, an empty `calc()`, a percentage | 9 | 6 | 0 |
| `cz4` | an unknown `env()` (declared text kept, initial value computed) | 4 | 4 | 0 |
| `cz5` | a `var()` substituted before the read (`--x: 2`) | 5 | 4 | 0 |
| | | **41** | **34** | **0** |

The seven lines that already agreed are the refusals — `calc(1px)`,
`calc(1 + 2px)`, `calc( 1+2 )`, `calc(1 + 2%)`, `calc()` — and the bare
`var(--x)` a substitution answers on `main` already.

What the browser taught, line by line:

- the declared text is always a `calc()`, even for a whole number
  (`calc(2 * 3)` is `calc(6)`), and a `min()`/`max()`/`clamp()` is written back
  inside one;
- a fraction keeps its text declared (`calc(7 / 2)` is `calc(3.5)`) and rounds
  computed (`4`);
- the rounding is **half up**: `calc(2.5)` is 3, `calc(-2.5)` is −2,
  `calc(-0.5)` is 0;
- each property clamps its own range: `z-index` at 2147483647,
  `column-count` at one column (`calc(0)` and `calc(-1)` compute `1`);
- a calculation that makes a length is no integer;
- `calc( 1+2 )` is refused — the `+` needs a space on each side, and this
  engine's parser was willing to read it;
- a calculation waiting on a `var()`/`env()` keeps its text and computes the
  initial value; with the custom property set, it computes the number.

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`ValueKind::Integer`** takes a math function. A static one is evaluated and
   written back as `calc(<number>)`; one that makes a length, one whose `+`/`-`
   is unspaced, and one that will not parse are refused; one holding a `var()`
   or an `env()` is kept as written, which is what the browser answers for it.
2. **`computed_longhand`** turns an integer property's `calc()` into the integer
   it makes, rounded half up and clamped (`z-index` to the `int32` range,
   `column-count` to at least one). A calculation still holding an `env()` after
   the substitution read is invalid at computed-value time and answers the
   initial value — `z-index` `auto`, `order` `0`.

`include/litebird/css/Calc.hpp`:

3. **`calc_integer_round(text, out)`** — the one place the rule lives: the
   spacing rule first (`calc_detail::operator_spacing_ok`, already in the tree),
   then `calc_eval_text`, then a refusal for a dimension, then `floor(n + 0.5)`.

`src/css/StyleResolver.cpp`:

4. **`z-index`** and **`column-count`** read a math function the same way into
   the style the layout uses, so what is painted is what `getComputedStyle`
   says: a box with `z-index: calc(3)` stacks at 3, a `column-count: calc(1.5)`
   is two columns, and `calc(2147483648)` is the ceiling an `int` holds.

## What is left

- Above 2^31 the browser writes its own seven-digit number (`calc(2.14748e+09)`);
  the engine writes the number it folded. Only the computed value is held to the
  browser there.
- `orphans`, `widows` and the other integer-valued properties with no grammar
  entry here are not `ValueKind::Integer`, so `orphans: calc(2 + 1)` still reads
  back as written where Chromium folds it to `calc(3)`. A row of its own.
- `order` never reaches the layout (no flex order in this engine), so only its
  declaration and computed value are mended.

## Checks

- `make -j2 test` — **1099/1099** suites pass, the new one included
  (`tests/suites/1237-a-calc-that-makes-an-integer.cpp`, six blocks over the 41
  readings above).
- `make -j2 dom-conformance` — 678/678, unchanged.
- `make -j2 conformance` — DOM tree construction 1973/1973, unchanged.
