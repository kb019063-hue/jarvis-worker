# A `min()`/`max()`/`clamp()` percentage compares against the containing block

**Phase 1270, [finding 1270](../findings/1270-the-comparison-was-made-against-the-viewport.md).**
Task: "What the DOM corpus cannot ask" ([task](../tasks/what-the-dom-corpus-cannot-ask.md),
row 775). Measured against Chromium 158.0.0, the install `make reference-diff`
uses (`build/reference`), on 20 December 2026. Agent Teal.

## What was wrong

Phase 755 gave every box length's `calc()` percentage the containing block: the
cascade kept the percentage and the length part apart (`ComputedStyle::calc_parts`)
and `LayoutBox::resolve_percentages` added the two where the block is named. It
left the comparisons on the viewport, and said so in its own write-up: comparing
a percentage with a length is a question of magnitudes, a percentage is not one
until it has a block to be a share of, and the cascade has no such block.

So `split_calc_percentage` answered false for a `min()`/`max()`/`clamp()` that
mixed the two, and `resolve_calc_functions` then evaluated the whole expression
against the viewport. In a 600px block, `width: min(50%, 400px)` came back as the
viewport's 400 rather than the block's 300; `max(50%, 400px)` was 400 either way,
which is why the defect hid. `clamp(100px, 50%, 400px)` was 400, `min(25%,
500px)` was 200 (half the 800px viewport, floored by nothing) and `max(75%,
100px)` was 600. The same was true of `height`, `min-`/`max-height`, the four
margins, the four paddings, the four insets and `text-indent`.

Phase 755's suite pinned the old behaviour on purpose ("the comparison is still
made against the viewport … so that the day it changes it is a change in a suite
and not a mystery"), so that assertion is rewritten here rather than removed.

## What changed

The expression is kept whole and answered where the block is named.

- **`include/litebird/css/Calc.hpp`** — `CalcContext` gained
  `double percent_basis = -1.0`. `eval`'s `min`/`max` now compare magnitudes
  (`px + percent * basis / 100`) when a basis is set and keep the winner's own
  px/percent pair, so the answer is the winning operand rather than a share
  re-derived from the comparison. `clamp` is `min(max(v, lo), hi)` and keeps
  whichever of the three wins. A percentage that meets a length still fails when
  `percent_basis < 0`: a `min(10vw, 400px)` is not a basis question and the
  cascade's own resolver still answers it.
- **`include/litebird/css/StyleResolver.hpp`** — `CalcParts` gained a
  `Deferred` record: one canonical expression per property, held as a
  `std::shared_ptr<const Deferred>` and written copy-on-write
  (`set_deferred`). `operator==` compares it, so two styles that differ only in
  one kept expression do not share a cached style.
- **`src/css/StyleResolver.cpp`** — `split_calc_percentage` gained a
  `std::string& deferred` out-parameter. When a no-basis `eval` fails and the
  expression has a percentage, it retries with `percent_basis = 100`; if that
  resolves, the expression is a basis question, so the canonical text is stored
  and both numbers are zero. `deferred_slot` maps a physical property to its
  slot, `calc_has_percentage` is the test, and all six call sites (the box
  dimensions, the insets, the margins, the paddings, `text-indent`) record it.
  The style hash mixes the expressions. A deferred `width`/`min-width`/
  `max-width` also keeps the cascade's viewport answer in the field: the table
  algorithm reads a cell child's width *before* layout to size its column, and
  an `auto` there collapses the column.

  The kept expression has its `em` and `rem` rewritten to the pixels they stand
  for on the element being cascaded (`resolve_font_units`), because those two
  are not of the containing block: `em` is the element's own font size and
  `rem` the root's, and the cascade has just settled both. The first cut stored
  the raw units, so layout answered them with the evaluator's 16px default and
  `width: min(50%, 10em)` in an 800px block under a 25px font came back as 160
  where Chromium 158 answers 250 (the trial's four LOST lines, and
  `text-indent: min(50%, 2em)` as 32 where Chromium answers 50). The cascade is
  the only place both font sizes are known at once, so the rewrite belongs
  there.
- **`src/layout/LayoutBox.cpp`** — `resolve_percentages` answers every non-empty
  slot with the basis the property asks for: the containing block's width, its
  height, `max(0, height)` for `top`/`bottom`, and the block's own content width
  for `text-indent` (in `layout_inline_formatting_context`). A `min-height`
  against no definite height is `auto`, which is worth 0, so its comparison is
  still made; `height` and `max-height` are indefinite as a whole, as a bare
  percentage is (CSS 2.1 §10.5, §10.7).

## How it was verified

Three pages, `tools/watch/try.sh` with `main` as `TRY_LOT` (the binary of
`aaa30ff`, this branch's base):

```
t775c: 11 lines; differ from the browser: main 10, with it 0; mended 10, LOST 0
mh:    18 lines; differ from the browser: main 17, with it 0; mended 17, LOST 0
td:     7 lines; differ from the browser: main  5, with it 4; mended  1, LOST 0
```

`t775c` is the row's page: `width`/`height`/`min-width`/`max-width`, `margin-left`,
`padding-left`, a relative `left`/`top`, and `text-indent`, each a `min()` or
`max()` of a percentage and a length. On `main` `width: min(50%, 400px)` is 400
and `max(100px, 75%)` is 600; with the change they are 300 and 450, as Chromium
158 answers, and the other nine lines were already right or are mended.

`mh` is the height family against a block of a definite height and one of an
auto height: `height`, `min-height` and `max-height` as `min()`/`max()`, and an
absolutely positioned `top`. The auto-height cases are where the indefinite
basis shows — `max(50%, 100px)` is 100 (the percentage is `auto`, worth 0) and
`min(50%, 100px)` is `auto`, as a bare percentage is.

`td` is a table cell, where the width is read before layout. It is the reason a
deferred width keeps the viewport answer: without that fallback the first column
collapsed to 12px and every line of the second moved. With it the column is 402
and `LOST` is 0.

`/tmp/pr4/edge` (10 lines) is the comparison's edges: a 300px and a 1000px
block (so the basis decides which operand wins), `clamp`'s lower and upper
limits, a negative share (`min(-50%, 400px)` is -300, which a width clamps to
0), a `border-box` width with 100px of padding, and `margin-left:
max(50%, 400px)`. Six differ on `main`, none with the change, `LOST` 0.

`/tmp/pr6/wide` (17 lines) is the font-relative battery the trial sent back:
`min`/`max`/`clamp` of a percentage and `10em`/`10rem`/`8em`/`8rem` on `width`
under a 25px element font and a 20px root, the same units on `padding-left`,
`margin-left`, `text-indent` and an absolute `left`/`top`, and the height family.
On `main` the four `em`/`rem` widths are 250/200/200/160 (Chromium's answers) and
the first cut of this phase made them 160/160/128/128; with the rewrite they are
250/200/200/160 again, and `text-indent: min(50%, 2em)` is 50. One line of the
page still differs from the browser — the `y` of the absolute box, which is the
accumulated line-height difference of the five boxes above it (the engine's
default face is shorter than Chromium's), not a comparison — and `LOST` is 0.

`tests/suites/1270-min-max-clamp-compare-against-the-containing-block.cpp` holds
the width family (both operand orders, `clamp`, a `calc()` sum around a `min()`,
a `min()` of two lengths), the height family (definite and indefinite, and the
`min-height` exception), the edges (margin, padding, a relative inset on both
axes, `text-indent` measured by the first word's left edge), the font-relative
units (`em` against the element's own 25px font, `rem` against a 20px root, and
`text-indent: min(50%, 2em)`), the controls (a bare percentage, `calc(50%)`,
`min(10vw, 400px)`), and **it is red on the base at its
line 58** —

```
test_suite: ./tests/suites/1270-min-max-clamp-compare-against-the-containing-block.cpp:58:
  Assertion `width_of("width:min(50%, 400px);height:10px", "") == 300' failed.
```

— and green here. `tests/suites/755-calc-percentage-basis.cpp`'s pinned viewport
assertion is rewritten to the block's 300.

`make -j2 test` is **1122 engine suites green** and the cross-origin
Window/Location and MessageChannel suite **114 checks, 0 failures**.
`python3 tools/ci/check_suites.py`, `python3 tools/ci/check_rows.py`,
`make check-numbers` and `python3 tools/ci/check_docs.py --base origin/main`
are 0 failures; `make -j2 asan-suite
SUITE=tests/suites/1270-min-max-clamp-compare-against-the-containing-block.cpp`
passes.

## What is still open

Nothing of this task's. The row is struck through in `AGENTS.md` by this pull
request.

Two neighbours are not this task. `getComputedStyle` still echoes the raw
`min(50%, 400px)` for `margin-left`, `padding-left` and `left` where a browser
answers the used `300px` (`/tmp/pr4/calc6`: 5 lines differ, 0 mended, 0 LOST —
the boxes behind them are right). And a table *cell* declared
`width: calc(50% + 10px)` still takes the share and not the 10px in
`FloatTableLayout`'s own percentage-column pass, which reads `width_percent`
directly (CSS 2.1 §17.5.2); that is the task file's own still-open line.
