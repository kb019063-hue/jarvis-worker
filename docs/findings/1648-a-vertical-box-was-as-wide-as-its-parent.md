# Finding 1648 — a vertical box was as wide as its parent

Status: **open in part**. Phase 1648
(`docs/phases/1648-a-vertical-boxs-size-is-its-content.md`) takes row
[990](../../docs/tasks/990-the-layout-does-not-read-writing-mode.md)'s next
piece after Phase 1610 gave the mode its block cursor: where a box in the mode
gets its own two sizes from. The row is not closed — the lines of such a box, the
painter's orientation, floats and the `sideways-` spellings are still open.

## What it was

`layout_block` resolved the width as CSS 2.1 §10.3.3 does for a block-level box
in normal flow, and its height as an `auto` height from the vertical stacking it
had just done. Both are the wrong questions in a vertical writing mode, where
`width` is the **block** size and `height` the **inline** size (CSS Writing
Modes 3 §7.3): an `auto` width is the content's extent across the page, never a
fill of the containing block, and an `auto` height is the extent the content
needs along the axis the lines stack on, not the sum of the children's heights.

| page, in an 800px body (Chromium 158.0.8127.0) | Chromium | this engine before |
| --- | --- | --- |
| `vertical-rl` holding a 40 by 20 box | `40x20` | `800x20` |
| the same holding a 40 by 20 and a 30 by 10 box | `70x20` | `800x30` |
| two children stating only `height: 60px` and `height: 25px` | `0x60` | `800x85` |
| `margin: 0 10px`, one 40 by 20 box | 40 wide at x 10, margins `10px` each | 800 wide, the end margin holding 750 |
| `margin: 0 auto`, one 40 by 20 box | 40 wide at x 380, margins `380px` each | 800 wide at 0 |

The last two rows are a second mistake of the same family Phase 1610 mended on
the other side: `resolve_in_flow_horizontal_margins` solved the box's own
horizontal margins as the *inline* axis's, against the containing block, where in
a vertical mode they are the block axis's margins. `auto` is still the free
space there — an `auto` pair centres the box — but a stated pair keeps its
lengths and no leftover is written into the end margin.

## What closed it

The block size of a box in `vertical-rl`/`vertical-lr` that leaves `width` auto
is now the sum of its in-flow children's margin boxes across the page, the inline
size the tallest of them, and the box's own horizontal margins are solved for
`auto` only, after that width is known. Twelve hosts measured against Chromium
agree whole, the two bounds included: `min-width: 100px` holds a 40 wide content
open and `max-width: 30px` squeezes it, its child overflowing to -10.

## What it leaves

- **The lines of a box in the mode that holds text** — the inline formatting
  context and the painter, which are one phase each.
- **Floats inside the mode**, which are counted in neither extent today.
- **`sideways-rl`/`sideways-lr`** and the SVG spellings.
- **A vertical box's inline size filling a definite containing block**, which no
  reading here needed.
