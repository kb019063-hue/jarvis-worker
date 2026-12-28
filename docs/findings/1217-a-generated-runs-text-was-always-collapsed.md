# A generated inline run's text was always collapsed

**Finding 1217, [phase 1217](../phases/1217-a-generated-runs-white-space-is-kept.md).**
An inline `::before`/`::after` run laid its text out as if `white-space` were
`normal`, whatever the box's `white-space` said: the content's newlines and
doubled spaces were collapsed away. Found while measuring Phase 990 (a
block-level generated box is in the element's flow) on 9 December 2026,
which had given the block-level box the right treatment and left this
branch as Phase 215 wrote it.

## The fault

`generated_box`'s inline branch in `src/layout/LayoutTree.cpp` ended in
`LayoutBox::create_text(nullptr, collapse_whitespace(final_content), …)` —
one text treatment for every `white-space`. A text node of an element goes
by three (`build_boxes`: `preserves_spaces()` keeps everything,
`preserves_newlines()` keeps the newlines, anything else collapses), and
since Phase 990 so does a block-level generated box's text node. So
`content: "a\A b"; white-space: pre` was one 12px line in a 10px/12px
monospace block where Chromium 158 breaks it in two (24px), `pre-wrap` and
`pre-line` collapsed the same, and `content: "a  b"; white-space: pre` lost
a space sideways.

## The mend

The inline branch takes the same three cases now, keyed on the generated
box's own computed `white-space` — set on the pseudo or inherited from its
host (CSS Pseudo-Elements 4 §2). The run's style, its background images,
and the newline-to-line-break mechanics are untouched.

Verified by
`tests/suites/1217-an-inline-generated-box-keeps-white-space-pre-text.cpp`
(13 cases, the oracle Chromium 158.0.8127.0) and by
[the phase's trial](../phases/1217-a-generated-runs-white-space-is-kept.md):
`mended 6, LOST 0` on a 14-line page whose controls are a `white-space:
pre` text node and Phase 990's block-level generated box.

## Still open

Nothing of this question. The neighbouring generated-box gaps are their own
rows: the run takes no padding or border (row 120), its text is not joined
to the text after it when a line breaks (row 121), and its used size is not
answered for `counter()`, `counters()`, `open-quote` or `var()` content
(row 131).
