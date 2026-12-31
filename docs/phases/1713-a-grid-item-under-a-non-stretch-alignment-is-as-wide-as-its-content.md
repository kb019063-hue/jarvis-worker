# Phase 1713 — a grid item under a non-stretch alignment is as wide as its content

A grid item whose `width` is `auto` and whose alignment in its track is not `stretch` is as
wide as its content, not as wide as the track (CSS Box Alignment 3 §6; CSS Grid 1 §6.6).
The alignment then places that box in the track: `center` puts a box of content width in
the middle of the track, `end` at its far edge, `start` at its near one.

The engine laid the item out at the width of its track and then only moved it, so the
alignment had nothing to centre. An empty item — no width, no content, no margin — came
out 50 wide at the track's start, where Chromium 158 has it 0 wide at the track's middle.
This is the row of
`docs/tasks/1661-justify-items-centres-an-empty-auto-item.md`, and its write-up for the
engine is the finding below.

## Change

`src/layout/LayoutBox.cpp`:

- A new helper `grid_item_fits_content_width` answers whether a box is a grid item that
  is sized by its content: its parent is a grid, it is in flow and not floated, it is
  neither a replaced element nor an iframe (those keep their own sizing), its `width` is
  `auto` (no length, no percentage, no keyword), and the alignment that applies to it —
  `justify-self` over `justify-items` — is not `stretch`.
- `layout_block` measures such an item the way it measures a `fit-content` box: the
  content's min-content and max-content widths, clamped against the space available in
  the track. The measure happens before the children are laid out, because it is the
  width they are placed in.
- `layout_inline_formatting_context` makes the same measure for a grid item whose content
  is inline, which is laid out there.

The `stretch` case is untouched: a stretched item still fills its track, and `layout_grid`
still sets its width to the area's. The alignment branch in `layout_grid` then places the
box the container's algorithm gives it, which is now the box's own width.

## Measurement

Chromium 158.0.0 and the engine on `main` at `ffb8c8f`, read through
`getBoundingClientRect()`. A 300px grid with `grid-template-columns: auto 50px`, a 30px
first item and a second item in the 50px track, which runs from x = 250 to x = 300 (the
`auto` track takes the free space).

| the second item | Chromium 158 | the engine on `main` | this phase |
| :--- | :--- | :--- | :--- |
| empty, `justify-items: center` | x = 275, w = 0 | x = 250, w = 50 | x = 275, w = 0 |
| empty, `justify-items: start` | x = 250, w = 0 | x = 250, w = 50 | x = 250, w = 0 |
| empty, `justify-items: end` | x = 300, w = 0 | x = 250, w = 50 | x = 300, w = 0 |
| empty, `justify-self: end` | x = 300, w = 0 | x = 250, w = 50 | x = 300, w = 0 |
| text (`hi`), `justify-items: center` | x = 267.703, w = 14.594 | x = 250, w = 50 | x = 267.707, w = 14.586 |
| `width: 40px`, `justify-items: center` | x = 255, w = 40 | x = 255, w = 40 | x = 255, w = 40 |
| `width: 25%`, `justify-items: center` | x = 268.75, w = 12.5 | x = 268.75, w = 12.5 | x = 268.75, w = 12.5 |
| empty, the default `stretch` | x = 250, w = 50 | x = 250, w = 50 | x = 250, w = 50 |

The text row differs in the last decimals: the engine measures `hi` at 14.586 and
Chromium at 14.594, a difference in the font metrics that is there without this phase
(a `hi` in a plain `inline-block` measures the same 14.586 in the engine). The item is
centred on its own width in both.

The last three rows are the ones the change must not touch: a width the page declares is
the item's own, a percentage is the page's share of the track, and the default `stretch`
still fills it.

## Suite

`tests/suites/1713-a-grid-item-under-a-non-stretch-alignment-is-as-wide-as-its-content.cpp`:
one `TEST`, with the eight rows above read through `getBoundingClientRect()`. The
measurements are Chromium 158's own.

The suite fails without the change (the helper made to answer "never" fails five of the
eight assertions) and fails with only the `layout_inline_formatting_context` branch
removed (the text row), so both halves of the change are held to the page.

## Not in this phase

- The block axis: an item under `align-items: center` is as tall as its content for the
  same reason, and the engine stretches it to the row. That is the other half of the
  alignment, and it is left open.
- An item with a `min-width` or a `max-width`: the clamps still apply over the measured
  width, as they do over any other.
