# An inline generated box collapses the text that `white-space: pre` keeps

**Still open:** an inline `::before` or `::after` box — one whose computed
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

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, the inline branch), `tests/suites/`

## Described in

CSS Text 3 §4.1 (white space processing); CSS Pseudo-Elements 4 §4.1;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

One branch of the function Phase 990 changed, and the one it did not. The
block-level box two lines below it is the pattern: the same three cases a
text node of an element goes by.
