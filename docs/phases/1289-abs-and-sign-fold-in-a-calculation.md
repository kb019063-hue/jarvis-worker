# Phase 1289: `abs()` and `sign()` fold in a calculation

Row `docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`, its last
"What is left" item, [finding 1289](../findings/1289-abs-and-sign-were-echoed-as-written.md).

## What was wrong

`abs()` and `sign()` were evaluated — the computed value of
`margin-left: calc(abs(-4em))` was `64px` — but the **declaration's echo** kept
the text as it was written, and the type errors they make were declarations:

```
margin-left: calc(abs(-1px))       here "calc(abs(-1px))"   Chromium 158 "calc(1px)"
margin-left: calc(abs(4em))        here "calc(abs(4em))"              "abs(4em)"
margin-left: calc(sign(1em) * 2em) here "calc(sign(1em) * 2em)"      "calc(2em * sign(1em))"
margin-left: calc(sign(-1) + 1px)  here "calc(sign(-1) + 1px)"       ""
margin-left: calc(sign(1px))       here "calc(sign(1px))"            ""
```

`abs(` and `sign(` were not even in the family `normalize_length` reads, so
`margin-left: abs(-4em)` — a declaration in the browser — was no declaration
here.

## The measurements

Five pages, read whole in Chromium 158 through `tools/watch/chrome.sh` before
any code was written and again after.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `sg` | `abs()` over absolute and relative arguments, a stylesheet's rule, products | 30 | 30 | 2 |
| `sg2` | `sign()` in number slots, `abs()`/`sign()` products, `width` | 19 | 16 | 9 |
| `sg3` | a kept `min()`/`max()`/`abs()` computed | 6 | 4 | 0 |
| `sg4` | percentages inside `min()`/`max()`/`abs()` | 10 | 9 | 5 |
| `sg5` | a math function without `calc()` in a length, `width` and `height` | 9 | 6 | 4 |
| | | **75** | **65** | **20** |

The twenty are in three causes, each named in the finding and in a row: a
percentage in a computed length (7), the number slots' echo (7, and row 907's
own question), and `width`/`height`'s used size (6).

## What changed

1. **`include/litebird/css/Calc.hpp`** — `abs` and `sign` join the folded form:
   `only_math_functions` admits them, `type_mask` gives `abs()` its argument's
   type and `sign()` a number, `abs_sign_term` folds them over an absolute
   value (`is_absolute`: numbers, `px`, `s`, `deg`) and keeps them whole
   otherwise with their argument folded, a kept `sign()` is a factor a product
   may hold and is written after the length, and a value that is one function
   call is written without a `calc()` (`single_call_body`).
2. **`include/litebird/css/GridGrammar.hpp`** — `grid_calc_family` knows `abs(`
   and `sign(`, the family the length and number grammars ask about.
3. **`include/litebird/css/Calc.hpp`**, further: `folded_unit` takes the
   container units, a kept `sign()` product is written in parentheses as a sum's
   term, and a scalar beside the product folds into the length
   (`2 * (sign(1em) * 5px)` is `10px * sign(1em)`).
4. **`src/js/DomStyleBindings.cpp`** — `normalize_length` takes the two; a
   length's computed value resolves a kept `min`/`max`/`clamp`/`abs`/`sign` to
   the length it makes. That last part mends a hole Phase 932 left: a kept
   `min(1px, 2em)` answered its own declaration as its computed value.

## What is left

- A percentage in a computed length: `margin-left: min(1px, 10%)` is
  `78.3906px` in the browser and its declaration here; `calc(abs(50%))` the
  same. A row of its own.
- `width`/`height`: `calc(abs(4em))` computes `0px` here and `64px` there, and
  a negative width is not clamped to zero. The used size is layout's.
- The number slots: `opacity: calc(sign(-4em))` echoes `calc(-1)` where the
  browser echoes `sign(-4em)`; row 907 keeps that bullet.

## Checks

- `make -j2 test` — **1139/1139** suites pass, the new one included
  (`tests/suites/1289-abs-and-sign-fold-in-a-calculation.cpp`, seven blocks over
  the readings above).
- `make -j2 diff-computed`, `diff-style-api`, `diff-declarations` — 0
  disagreements each, ledgers empty.
- `make -j2 wpt` — **9570 of 9824 subtests, 0 unlisted**, the floor exactly.
  This phase had broken that lane at 9568 for an hour: `sign()` typed as a
  number turned a value holding a container unit into a type error, because
  `folded_unit` did not know `cqw` though `grid_length_unit` did. The units are
  in `folded_unit` now, the parenthesised product and the folded scalar are the
  browser's answers (measured), and the WPT case has its own block in the suite.
- The full suite caught one regression while this was written — a `line-height`
  of `max(100%, 20px)` lost its basis when a percentage-holding function was
  answered early — and the resolver leaves that case to the code below it now.
