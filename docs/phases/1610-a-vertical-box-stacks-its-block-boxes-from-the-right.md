# Phase 1610: a vertical box stacks its block boxes from the right

In `vertical-rl` the block axis runs right to left and the inline axis top to
bottom; in `vertical-lr` the block axis runs left to right (CSS Writing Modes 3
§2.1, §3.1). So the block-level boxes of a box in either mode are stacked from
its block-start edge — the right one in `vertical-rl` — and each of them sits at
its inline start, which is the top. This engine stacked every box down the page
and left every box at the left edge in both modes: nothing in the block
algorithm read `writing_mode`.

This is row
[990](../../docs/tasks/990-the-layout-does-not-read-writing-mode.md)'s first
phase — the row said a vertical layout "is where a phase of its own starts" —
and the first of the four things it lists: the block direction from the right.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` and in this
engine with the same script before and after the change (`/tmp/vm5/p{,c}.js`),
each cell the box's frame in its host as `x,y` off the host's origin, then its
`margin-left`/`margin-right` where the case is about margins:

| page | Chromium | before | now |
| --- | --- | --- | --- |
| 300 by 100 `vertical-rl`, a 40 by 20 box then a 30 by 10 one | `260,0` and `230,0` | `0,0` and `0,20` | Chromium |
| 300 by 100 `vertical-lr`, the same two boxes | `0,0` and `40,0` | `0,0` and `0,20` | Chromium |
| `block-size: 120px; inline-size: 80px`, one 40 by 20 box | `80,0` | `0,0` | Chromium |
| a 40 by 20 box with `margin: 10px` | `250,10`, `10px/10px` | `10,0`, `10px/10px` | Chromium |
| a 40 by 20 box with 5px padding and a 2px border | `246,0` — 54 by 34 | `0,0` | Chromium |
| a 40 by 20 box with `margin-left/right: auto` | `260,0`, `0px/0px` | `130,0`, `130px/130px` | Chromium |
| 200 by 90 `vertical-rl` holding a 50 by 40 `vertical-rl` box of two 15px boxes | `150,0`; `30,0` and `15,0` | `0,0`; `0,0` and `0,15` | Chromium |
| 300 by 100 `horizontal-tb`, the first case's two boxes | `0,0` and `0,20` | `0,0` and `0,20` | Chromium |

The last row is the guard: the horizontal page is what it was.

## The change

- **The block cursor** at the end of `layout_block`, in `src/layout/LayoutBox.cpp`:
  a box in one of the two modes, whose two sizes are both stated and which holds
  no float of its own, places its in-flow block-level children again — from its
  block-start edge, at its inline start, advancing across by each child's margin
  box. The children were laid out by the loop above (which is the horizontal
  algorithm, untouched), so this is a placement of boxes already made, through
  `shift_position`, and their own contents move with them.
- **The horizontal margin equation**, `resolve_in_flow_horizontal_margins`: it
  solves the *inline* axis's margins against the containing block (CSS 2.1
  §10.3.3), which in a box whose parent is in a vertical mode are not the inline
  axis's margins at all. It now steps aside for those parents, so `auto` is 0 on
  the block axis and no leftover is written into the end margin — Chromium gives
  a 40px box in a 300px `vertical-rl` box `margin-right: 0px`, where the
  equation had given it 260 and the block cursor then placed it at 0.
- **The auto-margin solve** in the child loop of `layout_block` steps aside for
  the same reason: `margin: 0 auto` centred a box on the block axis, at 130 with
  both used margins 130, where Chromium puts it at the block-start edge with both
  margins 0.

## What it does not do

- **A box in the mode whose block size is `auto`.** It still takes the width its
  containing block gives it — 800 for a `vertical-rl` div in an 800px body —
  where Chromium shrinks it to its content, 40. The placement above is gated on
  both sizes being stated for exactly this reason: without a block size there is
  no edge to stack from.
- **A box in the mode whose inline size is `auto`** keeps the height the
  vertical stacking above found, which is the sum of its children's heights where
  Chromium's is its longest child's inline extent.
- **The lines of a box in the mode.** The inline formatting context still sets
  every line along the horizontal axis and the painter still draws every run to
  the right from its position, so the text of such a box is not vertical yet.
  A box whose only content is text is 300 wide here, as before, so its line boxes
  land where they did; what this phase moves is the boxes that are narrower than
  their container.
- **Floats** inside the mode, `sideways-rl`/`sideways-lr`, and the SVG `tb` and
  `tb-rl` spellings.

## Where it runs

`tests/suites/1610-a-vertical-box-stacks-its-block-boxes-from-the-right.cpp`:
eight hosts — the two modes, the logical spelling of the sizes, margins and
`auto` margins, padding and border, a nested box in the mode, and a
`horizontal-tb` guard — each read as a child's frame relative to its host's, and
the margins' used values.
