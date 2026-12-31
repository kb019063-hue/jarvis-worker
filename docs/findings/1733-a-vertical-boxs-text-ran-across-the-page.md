# Finding 1733 — a vertical box's text ran across the page

Status: **open in part**. Phase 1733
(`docs/phases/1733-a-vertical-boxs-lines-are-columns.md`) takes the first step of
row [1669](../../docs/tasks/1669-the-lines-of-a-vertical-box-run-across-the-page.md)
— itself split from row
[990](../../docs/tasks/990-the-layout-does-not-read-writing-mode.md) — where the
inline formatting context of a box in a vertical writing mode is measured. The
row's later steps are still open: the painter's turn, `text-orientation`,
wrapping's finer rules, atomic inline boxes in a column, the selection's rects
and `vertical-align`.

## What it was

`layout_inline_formatting_context` never read `writing_mode`. It filled the
box's width with the containing block's, broke the text at that width, and
placed every line down the page — all three of them horizontal-axis questions
asked of a box whose inline axis is the page's vertical one (CSS Writing Modes 3
§5.1). So a `vertical-rl` div holding text was as wide as its parent and one line
tall, where Chromium 158 makes a column one `line-height` thick and as long as
the run:

| page, 800px body, `font: 16px/20px monospace` | Chromium 158.0.8127.0 | this engine before |
| --- | --- | --- |
| `vertical-rl`, `abc` | `20x28.91` | `800x20` |
| `vertical-rl; height: 60px`, a long string | `160x60`, eight columns from the right | `800x60` |
| `vertical-lr; height: 60px`, the same | `160x60`, columns from the left | `800x60` |
| `vertical-rl`, `abc<br>def` | `40x28.91` | `800x40` |
| `vertical-rl; height: 100px`, `abc` | `20x100` | `800x100` |
| `vertical-rl; min-width: 100px`, `abc` | `100x28.91` | `100x20` |

The row's headline case had stood since 11 December: 300 by 20 against 20 by
48.17 in a 300px block.

## What closed it

The lines of such a box are now columns. The room they break at is the box's
inline size — a stated `height`, or unbounded when `auto`, so the text runs as
far down the page as it needs and the box takes that length; each line is
placed at the block-start edge (the right in `vertical-rl`, the left in
`vertical-lr`) and the next beside it; a fragment's advance along its line
becomes its height and the line's thickness its width. The box's `auto` block
size is the thickness of all its lines under the `min-width`/`max-width` clamps,
and its inline size the longest column.

Thirteen hosts agree with Chromium 158.0.8127.0, the wrapped cases included: the
columns stand at 100, 120 and 140 from the right edge of a 160-wide box in
`vertical-rl` and at 0, 20 and 40 in `vertical-lr`, and the breaks inside them
fall where Chromium's do (its last column's run is 48.17 long in both). The one
number that differs is the face's advance — `abc` is 28.9 here against 28.91
there, which is what a horizontal `inline-block` of the same text answers in both
engines.

## What it leaves

- **The turn.** The glyphs are still drawn to the right from the fragment's
  place, so a column's text is painted across it and overflows the box. This is
  the next step of the row and the reason this phase asserts frames and column
  edges and no pixels: geometry first, and the painting of that geometry with it.
- **`text-orientation: upright`** (Latin stacked in em boxes instead of turned:
  `abc` is `20x57` in Chromium, three 19px boxes) and `text-combine-upright`.
- **An atomic inline box in a column** — an `inline-block`'s own inline size and
  the thickness it asks of the line — kept at its own place by this phase.
- **The selection and `Range` rects** of a box in the mode: they follow the
  columns' x now, but still report the horizontal run's width and height
  (Chromium's `abc` rect is `1,0,19,28.91`, this engine's `0,0,28.91,19`).
- **`vertical-align`**, floats inside a column, the leading split, `::first-line`
  and bidi reordering across columns.
