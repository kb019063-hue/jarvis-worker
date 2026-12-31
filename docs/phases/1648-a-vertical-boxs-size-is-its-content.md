# Phase 1648: a vertical box's size is its content

In a vertical writing mode `width` is the **block** size and `height` the
**inline** size (CSS Writing Modes 3 §7.3). So an `auto` width is not a fill of
the containing block — that is what an `auto` *inline* size does — but the
extent of what the box holds, measured across the page; and an `auto` height is
the extent the content needs along the axis its lines stack on. This engine
filled the width and stacked the children down the page, so a `vertical-rl` div
holding one 40 by 20 box was 800 by 20 inside an 800px body where Chromium 158
makes it 40 by 20.

Phase 1610 gave the mode its block cursor — children meeting the right edge in
`vertical-rl`, the left in `vertical-lr` — but only for a box that stated both
of its sizes, because an `auto` block size left no edge to stack from. This is
that row's next phase: the sizes the content gives the box, and the cursor that
starts at the edge those sizes make.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` and in this
engine with the same script before and after the change (`/tmp/as/p{,c}.js`,
`/tmp/as3/p{,c}.js`), in an 800px body; each cell is the box's own frame as
`width x height`, then a child's frame off the box's origin as `x,y,w,h`:

| page | Chromium | before | now |
| --- | --- | --- | --- |
| `vertical-rl` holding a 40 by 20 box | `40x20` | `800x20` | Chromium |
| the same holding a 40 by 20 and a 30 by 10 box | `70x20`, children at `30,0` and `0,0` | `800x30`, children at `0,0` and `0,20` | Chromium |
| `vertical-lr`, the same two boxes | `70x20`, children at `0,0` and `40,0` | `800x30` | Chromium |
| `height: 100px`, one 40 by 20 box | `40x100` | `800x100` | Chromium |
| `width: 300px`, a 40 by 20 and a 30 by 10 box | `300x20`, children at `260,0` and `230,0` | `300x30`, children at `0,0` and `0,20` | Chromium |
| a 40 by 20 box with `margin: 5px`, then a 30 by 10 one | `80x30`, the first at `35,5` | `800x40`, the first at `5,5` | Chromium |
| `padding: 7px; border: 3px`, one 40 by 20 box | `60x40`, the child at `10,10` | `800x40` | Chromium |
| two children stating only `height: 60px` and `height: 25px` | `0x60` | `800x85` | Chromium |
| `margin: 0 10px`, one 40 by 20 box | `40x20` at x 10, margins `10px` each | `800x20`, margins `10px` with 750 in the end one | Chromium |
| `margin: 0 auto`, one 40 by 20 box | `40x20` at x 380, margins `380px` each | `800x20` at 0 | Chromium |
| `min-width: 100px`, one 40 by 20 box | `100x20`, child at `60,0` | `800x20` | Chromium |
| `max-width: 30px`, one 40 by 20 box | `30x20`, child at `-10,0` | `800x20` | Chromium |

## The change

- **The block size from the content**, in `layout_block`: an `auto` width in one
  of the two modes starts at 0 and is set, after the children are laid out, to
  the sum of their margin boxes across the page; the `min-width`/`max-width`
  clamps are applied to that (the clamp block is now a lambda,
  `apply_width_clamps`, called from both places, because a content-based size is
  only known after the children).
- **The inline size from the content**: an `auto` height in the mode is the
  tallest of the children's margin boxes, where the vertical stacking above gave
  the sum of their heights (85 for a 60 and a 25 box, not 60).
- **The box's own horizontal margins**, where the containing block is
  horizontal: `resolve_in_flow_horizontal_margins` no longer solves them —
  CSS 2.1 §10.3.3's equation is about the *inline* axis, and for a box in a
  vertical mode the horizontal axis is the block one — and only its `auto` rule
  is kept, applied after the block size is known: an `auto` pair takes the free
  space (380 each in an 800px body) and a stated pair is kept as written, with
  no leftover written into the end margin (`10px` each, where the equation left
  750 there).
- **The gate comes off Phase 1610's cursor**, which was `s.width >= 0 &&
  s.height >= 0`: the sizes are settled before it runs now.

## What it does not do

- **Floats inside the mode.** A floated child is not counted in either extent,
  and the block cursor still steps aside for a box that holds one.
- **The lines of a box in the mode that holds text.** Its inline formatting
  context still sets them along the horizontal axis and the painter still draws
  every run to the right; a box whose own content is text returns before any of
  this (the formatting-context branch), so its size is what it was.
- **`sideways-rl`/`sideways-lr`** and the SVG `tb`/`tb-rl` spellings.
- **A box in the mode whose inline size should fill a definite containing
  block** — `height` of a vertical box that fills its parent's inline extent. Not
  measured here; every containing block these readings used had an `auto`
  inline size, where the content's own extent is the answer Chromium gives.

## Where it runs

`tests/suites/1648-a-vertical-boxs-size-is-its-contents.cpp`: twelve hosts —
one and two children in both modes, one size stated and the other taken from the
content, margins in the extent, padding and border, a content with no width at
all, the box's own margins (stated and `auto`), and the two width bounds.
