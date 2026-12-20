# Phase 1142 — a calc() sum writes its products as parenthesized terms, and a form both references refuse is no declaration

Task: "A `calc()` in a declaration is echoed as written where the references
write its canonical form" (`docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`,
row 738 of AGENTS.md). Finding 1142; agent Quorvel.

## 1. What was wrong

Phase 932 folded the echo of a `calc()`, but the folded form bailed out on
any sum that held a product of a comparison function, and on any value whose
type a length may not have: the text was kept as written, where jsdom
31.0.0 and Chromium 158.0 (measured three ways, agreeing on every case
below) write a canonical form or drop the declaration.

**A product is a term of a sum, in parentheses.** The scalar folds and comes
first, a division becomes the product of the reciprocal, and the plain terms
sort before every product term; the functions and products among themselves
keep the order they were written in.

| written | both references read back | this engine read back (before) |
| --- | --- | --- |
| `calc(min(10px, 2em) * 2 + 1px)` | `calc(1px + (2 * min(10px, 2em)))` | as written |
| `calc(1px - min(10px, 2em) * 2)` | `calc(1px - (2 * min(10px, 2em)))` | as written |
| `calc(min(10px, 2em) / 2 + 1px)` | `calc(1px + (0.5 * min(10px, 2em)))` | as written |
| `calc(2 * 3 * min(10px, 2em) + 1px)` | `calc(1px + (6 * min(10px, 2em)))` | as written |
| `calc(2 * (1px + min(10px, 2em)) + 1rem)` | `calc(1rem + (2 * (1px + min(10px, 2em))))` | as written |
| `calc(3 * max(1px, 2em) + 2 * min(10px, 2em))` | `calc((3 * max(1px, 2em)) + (2 * min(10px, 2em)))` | as written |
| `calc(min(10px, 2em) * 1 + 1px)` | `calc(1px + min(10px, 2em))` | as written |

A sum that holds a function stays whole inside its product (`2 * (1px +
min(10px, 2em))`); a coefficient of one is no product; and a lone product is
written without the parentheses (`calc(-2 * min(10px, 2em))`).

**A form both references refuse is no declaration.** The type walk refuses
what the types refuse: a number for a length (`calc(2)`, `calc(1px + 2)`), a
time or an angle (`calc(1s)`, `calc(1deg)`, `calc(1s + 1deg)`, `calc(50% +
1s)`), two lengths multiplied or divided (`calc(1px * 2em)`, `calc(10px /
2em)`, `calc(min(10px, 2em) * (1px + 2em))`), a reciprocal length
(`calc(1 / 1px)`), a min() across types (`min(1px, 1s)`, `min(1, 2px)`, `calc(2
+ min(10px, 2em))`), a clamp that is not three arguments (`clamp(1px, 2px)`),
and a closed text that does not parse (`calc(1px + )`). Each of those was
kept as written here; both references answer the empty string.

**The unit order is measured whole.** The two pairs the task left
unmeasured — `rem` against `px`, `dvh` against `vmin` — are measured in this
phase, with the `%` pairs; the sort by unit name matches every pair, as it
did the eight measured before.

## 2. How it was measured

Every value above ran three ways: jsdom 31.0.0 and Chromium 158.0 through
`tools/selectors/diff_selectors.py`'s runners, and this engine, each on a
fresh page through `setProperty` and through a `style` attribute. The probes
are in the phase's own records; the suite
`tests/suites/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.cpp`
pins each agreed answer. The declaration, values, computed and style-API
lanes were run before and after: `diff-values` 200 cases / 0 disagreements,
`diff-declarations` 200 / 0, `diff-computed` 200 / 0, `diff-style-api` 200 /
0, `diff-declarations-mutation` 199 perturbed / all reported.

## 3. What changed

- `include/litebird/css/Calc.hpp`: the folded value is now a `Folded` — the
  plain terms in the map that sorts them, and the terms that are functions
  or products in a vector that keeps their written order. `folded_body`
  writes a product term in parentheses whenever the term is one of a sum;
  `linearize` distributes a scalar over a plain factor and keeps a
  function-holding factor whole; `type_mask` is the type walk (a bitmask of
  number, length, percentage, time, angle; 0 is the refusal);
  `calc_refused` is the verdict for a caller that wants a length — spacing,
  then a closed text that does not parse (past `Parser::kMaxDepth` it is
  kept, which is the deep nest the tests pin), then the types.
- `src/js/DomStyleBindings.cpp`: `normalize_length` asks for
  `require_length` and refuses what `calc_refused` refuses; everything the
  folded form does not cover (var(), a division by zero, an exponent form,
  `abs()`) keeps its text as before.

## 4. Not in this phase, measured anyway

- **`abs()` and `sign()` fold in both references** — `calc(abs(1px))` is
  `calc(1px)`, `calc(abs(-1px))` is `calc(1px)`, `calc(abs(1px - 3px))` is
  `calc(2px)`, `calc(abs(4em))` is `abs(4em)`, `calc(sign(1px) * 2em)` is
  `calc(2em)`, `calc(sign(-1) + 1px)` is refused. Not in the row's list;
  left as written, and the row says so.
- **The exponent forms** — the references disagree (`1.23457e+06px`
  against `1000000px`); left as written, as the task says.
- **`min(1px, 2em, 3px)`** — jsdom drops the third argument, Chromium keeps
  it; the engine writes Chromium's, which is what it did before.
- **A division by zero** — both references write `calc(infinity * 1px)`;
  Phase 1057 measured it and left the text, because the stored text is laid
  out and an infinite length is not in the engine.
- **`calc(1px - (1px + min(10px, 2em)))`** — jsdom keeps the text,
  Chromium writes `calc(0px - min(10px, 2em))`; the engine now writes
  Chromium's, which is not graded either way.

## 5. Gates

`make test` 1,032 suites; `make suite SUITE=tests/suites/1142-…` and
`make -j2 asan-suite SUITE=tests/suites/1142-…`; the four lanes above and
the mutation run; `python3 tools/ci/check_suites.py`, `check_docs.py`.
