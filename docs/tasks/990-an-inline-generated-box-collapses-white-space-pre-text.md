# An inline generated box collapses the text that `white-space: pre` keeps

**What was wrong:** an inline `::before` or `::after` box — one whose computed
`display` is `inline`, which is what a generated box is when the page says
nothing — lays its text out as if `white-space` were `normal`. In a block
300px wide with `font: 10px/12px monospace`, `<div id=t1>one</div>` with
`#t1::before { content: "a\A b"; white-space: pre }` is `12px` high in the
engine and `24px` in Chromium 158.0.8127.0; `pre-wrap` and `pre-line` give
the same `12px` against `24px`. Measured on 9 December 2026 on the merge
base `a7a3bcee` and with Phase 990's layout alike.

`generated_box` in `src/layout/LayoutTree.cpp` sends an inline box's text
through `collapse_whitespace` whatever the box's `white-space` says. A text
node of an element is not treated so: `build_boxes` asks
`preserves_spaces()` and `preserves_newlines()` of its parent first, and
keeps the spaces, the newlines or both. Phase 990 gave the block-level
generated box that text-node path; the inline box was left as Phase 215
wrote it, being outside the task.

**An inline generated box keeps the text that `white-space: pre` keeps**
since Phase 1217 ([phase](../phases/1217-a-generated-runs-white-space-is-kept.md),
[finding](../findings/1217-a-generated-runs-text-was-always-collapsed.md)):
the inline branch takes the same three cases a text node and the
block-level generated box go by — `pre` and `pre-wrap` keep spaces and
newlines, `pre-line` keeps the newlines and collapses the spaces, anything
else collapses both. The row's three heights read 24 again (12 on `main`
`8e5b25a1`), `content: "a\A b\A c"` is 36, and the doubled spaces of
`content: "a  b"` are kept sideways. `tests/suites/1217-…` holds 13 cases;
the trial of the phase says `mended 6, LOST 0` on a page whose controls are
a `white-space: pre` text node and Phase 990's block-level box.

**Still open:** nothing of this row's question. The generated-box
neighbours are their own rows: the run takes no padding or border (row
120), its text is not joined to the text after it when a line breaks (row
121), and its used size is not answered for `counter()`, `counters()`,
`open-quote` or `var()` content (row 131). The row was not struck through
in the table while `AGENTS.md` was over its budget; it is struck through since
28 December 2026 (#1562), the file having 3,381 bytes of room again.

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, the inline branch), `tests/suites/`

## Described in

CSS Text 3 §4.1 (white space processing); CSS Pseudo-Elements 4 §4.1;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

One branch of the function Phase 990 changed, and the one it did not. The
block-level box two lines below it is the pattern: the same three cases a
text node of an element goes by.

**Struck in the table.** Nothing is left of the row's question: Phase 1217 gave
the inline generated box the three `white-space` cases a text node goes by, and
the neighbours above are rows 120, 121 and 131, not this one.
