# Finding 1289 — `abs()` and `sign()` are math functions, and the echo wrote them as they were typed

Row 907 is the differential that asks what a declaration gives back, and its
"What is left" named this item last: "**`abs()` and `sign()`** fold in both
references … Left as written; this is the row that wants them next." This is
that phase.

```
margin-left: calc(abs(-1px))          here "calc(abs(-1px))"   Chromium 158 "calc(1px)"
margin-left: calc(abs(4em))           here "calc(abs(4em))"             "abs(4em)"
margin-left: calc(sign(1em) * 2em)    here "calc(sign(1em) * 2em)"      "calc(2em * sign(1em))"
margin-left: calc(sign(-1) + 1px)     here "calc(sign(-1) + 1px)"       ""
margin-left: calc(sign(1px))          here "calc(sign(1px))"            ""
margin-left: min(1px, 2em)            here "min(1px, 2em)" computed same  "min(1px, 2em)" / "1px"
```

## What the browser does

75 readings over five pages (`sg`, `sg2`, `sg3`, `sg4`, `sg5`), read whole in
Chromium 158.0.0 before any code was written (CSS Values 4 §10.9, §10.10 and
§10.1):

- **A fold happens only over an absolute value.** `abs()` and `sign()` fold
  when their argument is a number or an absolute space — `px`, `s`, `deg` —
  and are kept whole when it is a relative unit, a percentage, or a kept
  function: `abs(1px)` is `calc(1px)`, `abs(-1px)` is `calc(1px)`,
  `abs(1px - 3px)` is `calc(2px)`, `abs(1e3px)` is `calc(1000px)`,
  `abs(0px)` is `calc(0px)`, `abs(min(1px, 2px))` is `calc(1px)` — where
  `abs(4em)` reads `abs(4em)`, `abs(-4em)` reads `abs(-4em)`, `abs(50%)` and
  `abs(-50%)` read themselves, and `abs(1px + 2em)` reads `abs(2em + 1px)`,
  its argument folded and sorted inside it.
- **A kept call at the top of a declaration has no `calc()` around it**:
  `abs(4em)`, `min(1px, 2em)`, `sign(50%)`. A product that begins with a
  number or a length is inside one: `calc(2 * abs(4em))`,
  `calc(2em * sign(1em))`.
- **`sign()` is a number** (so it is no length: `margin-left: calc(sign(1px))`
  is no declaration at all) and folds into what it multiplies wherever it
  stands: `sign(1px) * 2em` and `2em * sign(1px)` are both `calc(2em)`,
  `sign(-1px) * 2em` is `calc(-2em)`, `sign(0px) * 2em` is `calc(0em)`, and
  `sign(-0px)` is zero.
- **A kept `sign()` in a product is written after the length**:
  `sign(1em) * 2em` is `calc(2em * sign(1em))`,
  `sign(1px + 2em) * 2em` is `calc(2em * sign(2em + 1px))` — the argument
  folded, and `2em - 1px` staying a subtraction because its first term is
  positive.
- **The type errors are refusals**: `calc(sign(-1) + 1px)` and
  `calc(abs(1) + 1px)` are a number beside a length, and `calc(abs(1 - 3))` is
  a number where a length is wanted.
- **A math function stands where a length does**, with no `calc()` around it:
  `width: abs(-4em)` is a declaration — and `margin-left: abs(-4em)` reads back
  `abs(-4em)` and computes `64px`.
- **A kept `sign()` with a unit is a product, so a sum writes it in
  parentheses**: `calc(10px + (sign(1em) * 5px))` reads
  `calc(10px + (5px * sign(1em)))`, `calc(10px - (sign(1em) * 5px))` reads
  `calc(10px - (5px * sign(1em)))`; and a scalar beside it folds into the
  length — `calc(-1 * (sign(1em) * 5px))` is `calc(-5px * sign(1em))`,
  `calc(2 * (sign(1em) * 5px))` is `calc(10px * sign(1em))`,
  `calc(10px + (2 * (sign(1em) * 5px)))` is `calc(10px + (10px * sign(1em)))`.
- **A container unit is a length**: `calc(20cqw)`, `sign(20cqw - 10px)` and
  `flex: 1 1 calc(10px + (sign(20cqw - 10px) * 5px))` are declarations, and
  the last reads `1 1 calc(10px + (5px * sign(20cqw - 10px)))`.
- **A kept `min()`, `max()` or `clamp()` computes to its length**, which the
  engine had not done since Phase 932 wrote them bare: `min(1px, 2em)` is
  `1px`, `max(1px, 2em)` is `32px`, `clamp(1px, 2em, 3px)` is `3px`, on
  `margin-left` and on `width`.

## What the engine does now

- `include/litebird/css/Calc.hpp`: `abs` and `sign` are math functions the
  folded form covers (`only_math_functions`, `type_mask` — `abs()` takes its
  argument's type, `sign()` is a number), `abs_sign_term` folds them over an
  absolute value (`is_absolute`) and keeps them whole otherwise, a kept
  `sign()` is a factor a product may hold (`2em * sign(...)`), and a value that
  is one function call is written without its `calc()` (`single_call_body`).
- `include/litebird/css/GridGrammar.hpp`: `grid_calc_family` knows `abs(` and
  `sign(`, so a math function stands where a length or a number does.
- `include/litebird/css/Calc.hpp`, also: `folded_unit` knows the container
  units (`cqw`, `cqh`, `cqi`, `cqb`, `cqmin`, `cqmax`), which `grid_length_unit`
  had all along — without them a value holding one became a type error the
  moment `sign()` was typed, and the WPT flex lane (`flex: 1 1 calc(10px +
  (sign(20cqw - 10px) * 5px))`) went red at 9568 of its 9570 floor. A kept
  `sign()` product is a term of a sum in parentheses, and a scalar beside it
  folds into the length's coefficient.
- `src/js/DomStyleBindings.cpp`: `normalize_length` takes them; the computed
  value of a length resolves a kept `min`/`max`/`clamp`/`abs`/`sign` to the
  length it makes, and leaves a percentage to the rest of the resolver (a
  `line-height`'s basis is there, a margin's is not).

## What is left

- **A percentage in a computed length is left as a calculation.** Chromium
  answers `78.3906px` for `margin-left: min(1px, 10%)` — it has a containing
  block — where this engine answers the declaration's text; and it answers
  `392px` for `calc(abs(50%))` where this engine answers `abs(50%)`. The
  `calc(50% + 1px)` case has been the same since Phase 932. A row of its own.
- **A math function in `width` or `height` is not resolved to a length**, and
  a negative one is not clamped: `width: calc(abs(4em))` computes `0px` here
  and `64px` there, `width: abs(-4em)` computes `784px` (the used auto width)
  and `64px`, and `width: calc(1px - 3px)` computes `784px` where the browser
  clamps to `0px`. The used size is layout's, so this is its own row.
- **A number-slot property echoes the folded number where the browser keeps
  the call.** `opacity: calc(sign(-4em))` reads `calc(-1)` here and
  `sign(-4em)` there, computing `0`; `opacity: calc(sign(50%))` reads
  `sign(50%)` here and there, but this engine computes the text where the
  browser computes `1`. The number path evaluates instead of folding; it is
  row 907's own question, and stays there.

- **A container unit's computed value is left as written.** `calc(20cqw)` is
  `160px` in Chromium, which has the container's width, and `calc(20cqw)` here.
  The same shape as the percentage bullet above — a computed value that needs a
  basis the computed-value resolver has not got — and the row for that names it.

Measured on `main` `b449249` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the pages are `/tmp/sg/sg{,2,3,4,5}.js`.
**65 of the 75 readings differed on `main`; 20 differ with it — 7 the
percentage's, 7 the number slots', 6 `width`/`height`'s.**
