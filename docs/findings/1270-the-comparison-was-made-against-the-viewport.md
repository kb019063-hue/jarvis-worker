# Finding 1270 — the comparison was made against the viewport

**Status: fixed.** A `min()`, `max()` or `clamp()` comparing a percentage against
a length was evaluated against the viewport, because the comparison is of
magnitudes and the cascade has no containing block to turn the percentage into
one. The expression is now kept whole and answered by
`LayoutBox::resolve_percentages` against the block, and Chromium 158's answers
are the engine's.

**Severity:** any page that sizes a box with `min()`/`max()`/`clamp()` and a
percentage got the viewport's share instead of its parent's. `width: min(50%,
400px)` in a 600px block was 400 (half the 800px viewport) rather than 300;
`max(75%, 100px)` was 600 rather than 450; `min(25%, 500px)` was 200 rather
than 150. `max(50%, 400px)` was 400 either way, which is why the defect hid —
half the operands give the same answer under both bases. The same was true of
`height`, `min-`/`max-height`, the four margins, the four paddings, the four
insets and `text-indent`.

**Found by:** the row's own task file, `docs/tasks/what-the-dom-corpus-cannot-ask.md`,
which Phase 755 left open in so many words ("a `min()`/`max()`/`clamp()`
comparing a percentage against a length in a box length still resolves against
the viewport"). Phase 755's suite pinned the viewport behaviour deliberately, so
the change is a scoped task and not a regression.

**What changed:** `include/litebird/css/Calc.hpp` (`CalcContext::percent_basis`,
and `min`/`max`/`clamp` comparing magnitudes and keeping the winner's own
px/percent pair); `include/litebird/css/StyleResolver.hpp` (`CalcParts::Deferred`,
a shared copy-on-write record with one canonical expression per property);
`src/css/StyleResolver.cpp` (`split_calc_percentage` gains a `deferred`
out-parameter and detects a basis question by re-evaluating with
`percent_basis = 100`; `deferred_slot`; `calc_has_percentage`; the six call
sites; the style hash); `src/layout/LayoutBox.cpp` (`resolve_percentages`
answers each slot with the containing block's width or height, `max(0, height)`
for `top`/`bottom`, and the block's own content width for `text-indent`; a
`min-height` against no height is `auto`, worth 0, so its comparison is still
made). A deferred `width`/`min-width`/`max-width` keeps the cascade's viewport
answer as a fallback for the table algorithm, which reads a cell child's width
before layout to size its column. The kept expression's `em` and `rem` are
rewritten to the pixels they stand for on the element (`resolve_font_units`):
both are known to the cascade and neither is of the containing block, and
leaving them raw made layout answer them with the evaluator's 16px default.

**Measured:** against Chromium 158.0.0 (`build/reference`) on 20 December 2026,
beside the binary of this branch's base `aaa30ff`, with `tools/watch/try.sh`:
`/tmp/pr4/t775c` 11 lines, 10 differ on the base and 0 with the change —
**mended 10, LOST 0**; `/tmp/pr4/mh` 18 lines, 17 differ on the base and 0 with
the change — **mended 17, LOST 0**; `/tmp/pr4/td` 7 lines, 5 differ on the base
and 4 with the change — **mended 1, LOST 0** (the four that remain are the plain
percentage widths the task file lists as another item). `width: min(50%, 400px)`
is 400 on the base and 300 with it; `max(100px, 75%)` is 600 and 450;
`min-height: max(50%, 100px)` against an auto-height parent is `auto` (12) on
the base and 100 with it. The trial's own battery (`/tmp/pr6/wide`, 17 lines)
sent the first cut back with four LOST lines — `width: min(50%, 10em)` under a
25px font and `min(50%, 10rem)` under a 20px root answered 160 where Chromium
158 answers 250 and 200, and `text-indent: min(50%, 2em)` answered 32 where
Chromium answers 50 — because the kept expression still carried `em` and `rem`
into layout's 16px default. With the rewrite they are 250, 200, 200, 160 and 50,
and `LOST` is 0 (the one line that still differs is the `y` of the absolute box,
which is the accumulated line-height difference of the boxes above it).
`tests/suites/1270-min-max-clamp-compare-against-the-containing-block.cpp`
holds the width family, the height family, the edges and the controls; **it is
red on the base at its line 58** and green here.
`tests/suites/755-calc-percentage-basis.cpp`'s pinned viewport assertion is
rewritten to the block's 300. `make -j2 test` is **TESTCOUNT engine suites
green** and the cross-origin suite **114 checks, 0 failures**.

**What is still open:** nothing of this task's. `getComputedStyle` still echoes
the raw expression for `margin-left`, `padding-left` and `left` where a browser
answers the used value (`/tmp/pr4/calc6`: 5 lines differ, 0 mended, 0 LOST), and
a table cell declared `width: calc(50% + 10px)` still takes the share and not
the 10px in `FloatTableLayout`'s percentage-column pass — the task file's own
still-open line, and a different door.
