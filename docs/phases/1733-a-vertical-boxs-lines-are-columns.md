# Phase 1733: a vertical box's lines are columns

In a vertical writing mode the inline axis is the page's vertical one (CSS
Writing Modes 3 §5.1, §2.1): a line runs **down** the page, its runs advance
downward, and the box's inline size — its `height` — is the length they reach,
while the line's thickness along the block axis is one `line-height`. The box's
`width` is then the thickness of all its lines together. This engine broke and
placed every line across the page whatever the mode, so `abc` in `vertical-rl`
was 800 by 20 inside an 800px body where Chromium 158 makes it 20 by 28.91 — the
row's own headline case, measured on 11 December.

Phases 1610 and 1648 gave the mode its block cursor and its own two sizes for
**block** content. This is the inline formatting context's half: the lines of a
box that holds text are columns, and the box's sizes come from them.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` and in this
engine with the same script before and after the change (`/tmp/ifc2/q.html`,
`q.js`), in an 800px body with `font: 16px/20px monospace`; each cell is the
box's frame as `width x height`:

| page | Chromium | before | now |
| --- | --- | --- | --- |
| `vertical-rl`, `abc` | `20x28.91` | `800x20` | `20x28.9` |
| `vertical-lr`, `abc` | `20x28.91` | `800x20` | `20x28.9` |
| `vertical-rl; width: 40px`, `abc` | `40x28.91` | `40x20` | `40x28.9` |
| `vertical-rl; padding: 7px; border: 3px`, `abc` | `40x48.91` | `40x40` | `40x48.9` |
| `vertical-rl; height: 60px`, a long string | `160x60` | `800x60` | `160x60` |
| `vertical-lr; height: 60px`, the same | `160x60` | `800x60` | `160x60` |
| `vertical-rl; height: 40px`, four words | `80x40` | `800x40` | `80x40` |
| `vertical-rl`, `abc<br>def` | `40x28.91` | `800x40` | `40x28.9` |
| `vertical-rl; height: 100px`, `abc` | `20x100` | `800x100` | `20x100` |
| `vertical-rl; height: 60px`, one 16-letter word | `20x60` | `800x60` | `20x60` |
| `vertical-rl; min-width: 100px`, `abc` | `100x28.91` | `100x20` | `100x28.9` |
| `vertical-rl; max-width: 30px`, a long string | `20x375.69` | `30x20` | `20x375.69` |
| nothing at all | `0x0` | `0x0` | `0x0` |

The columns stand where Chromium puts them: eight columns of 20 from the right
edge of a 160-wide box in `vertical-rl` (100, 120, 140) and from the left in
`vertical-lr` (0, 20, 40), and the breaks inside them fall in the same places
(Chromium's own runs are 28.91, 28.91 and 48.17 long in the last column).

The one difference in the table is the face's advance: `abc` is 28.9 here and
28.91 there — 0.004 a glyph — which is exactly what a horizontal `inline-block`
of the same text answers in both engines, so it is the face and not the axis.

## The change

- **The room the lines break at** is the box's inline size in the mode, and not
  its width: a stated `height`, or unbounded when it is `auto`, so the text runs
  as far down the page as it needs and the box takes that length. This is what
  makes the wrapped cases fall out of the line breaker that was already there —
  it compares a pen against a capacity and does not care which way the page runs.
- **The placement pass** ahead of what was step 4: each line is placed as a
  column at the block-start edge (the right in `vertical-rl`, the left in
  `vertical-lr`) and the next beside it; a fragment's advance along the line
  becomes its height and the line's thickness its width, with the fragment's
  own progress down the column its y. The box's `auto` block size is the
  thickness of all its lines, under the same `min-width`/`max-width` clamps a
  filled width takes, and its inline size is the longest column — which the
  walk's `y_cursor` already carries into `content_height_from`.
- **Nothing changes for `horizontal-tb`**: the branch is the mode's.

## What this phase does not do

The row is four steps and this is the first: the **turn** of the glyphs is not
in it — `fragment_text_command` still draws the run to the right from the
fragment's place, so the text of these columns is painted across them and
overflows the box. The row's readings for a text box are geometry and the
painting of that geometry is the next phase, which is why the suite asserts
frames and column edges and no pixels. Also still open, and named in the row:
`text-orientation: upright`, wrapping's finer rules, an atomic inline box's own
inline size in a column, the selection and `Range` rects of a box in the mode
(they follow the columns' x now but still report the horizontal run's width and
height), and `vertical-align`.

## Files

`src/layout/LayoutBox.cpp` — `layout_inline_formatting_context`: the mode's two
flags at the top, the capacity the lines break at, and the column placement pass
before step 4.

`tests/suites/1733-a-vertical-boxs-lines-are-columns.cpp` — 13 hosts, each
compared with Chromium's frame (and the columns' edges), plus a horizontal
control.
