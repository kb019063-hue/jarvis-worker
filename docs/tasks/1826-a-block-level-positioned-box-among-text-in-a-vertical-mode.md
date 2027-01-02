# A block-level positioned box among text in a vertical writing mode is placed on the wrong axis

The rest of row 873, the block-level half. An absolutely positioned box whose `display` is
block, standing in a block that holds text, with no insets, takes its static position from the
line. In a horizontal writing mode the block axis is vertical, and the box is placed under the
line. In a vertical writing mode the block axis is horizontal, but the engine still puts the box
below the line, and keeps its inline position as the block-start edge of the horizontal mode.

Measured on 3 December 2026 against Chromium 158.0.8127.0 by `getBoundingClientRect`, with
`font: 16px/20px serif` and zero margins. Each page holds `<span>ab</span>` and then a block
`<div style="position:absolute;width:30px;height:20px">` with no insets:

| page | the box, Chromium 158 | the engine on `main` at `6fe8e8b` |
| :--- | :--- | :--- |
| `writing-mode:vertical-rl`, 300 x 300 | x 250, y 0 | x 270, y 19.78 |
| `writing-mode:vertical-lr`, 300 x 300 | x 20, y 0 | x 0, y 19.78 |
| horizontal, 300 wide | y 640 after the line | y 640 (agrees) |
| `direction:rtl`, horizontal | x 270, y 690 | x 270, y 690 (agrees) |

The inline-level static position of the same page agrees in every case measured on 3 December:
an out-of-flow `span` in an `rtl` line, also with Hebrew among the reversed runs (`218.08`,
`180.45`, `244.69` in Chromium against `218.086`, `180.477`, `244.695` here), so the rtl pen is
not part of this task.

## Files

`src/layout/LayoutBox.cpp`: the block-level branch of the static-position pass
(`pending.block_level`), and `resolve_out_of_flow_positions`, where a `vertical-rl` box whose
static position came from a line takes its right edge as the block-start edge.
`tests/suites/`.

## Described in

CSS 2.1 §10.3.7, §10.6.4; CSS Writing Modes 3 §7.1 (the block axis of a vertical mode);
`docs/tasks/873-an-absolutely-positioned-box-among-text.md`, the row's own file.

## Done by Phase 1826

An out-of-flow block box with no insets takes its block-start edge from the line in a vertical
mode, and its inline start at the line's top (
[phase](../phases/1826-a-block-level-positioned-box-among-text-in-a-vertical-mode.md),
[finding](../findings/1826-a-block-level-positioned-box-among-text-in-a-vertical-mode.md)).
Row 873's rtl pen was measured and agrees with Chromium, so it is not open.
