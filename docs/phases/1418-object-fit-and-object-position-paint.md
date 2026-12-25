# Phase 1418: `object-fit` and `object-position` paint

Row `docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md`
(row 118 of the table),
[finding 1418](../findings/1418-the-cascade-read-the-fit-and-the-painter-ignored-it.md).

## What was wrong

The row's sizing table (Phase 1006), its percentage heights (Phase
1375) and its one-dimension ratio (Phase 1279) all held; its last open
line did not: `object-fit` and `object-position` painted nothing
differently. The cascade read both (`getComputedStyle` answered
`contain` and `50% 50%`), and the painter stretched every picture into
its content box whatever the declaration said — no letterbox, no crop,
no intrinsic size, no movement. Measured against Chromium 158.0.0 on 24
December with `tools/watch/chrome.sh --files`, an 80x20 picture in
160x160 boxes:

| on the `<img>` (box `160x160`, `#ddd`) | Chromium 158 | here before | this head |
| :--- | :--- | :--- | :--- |
| `object-fit:fill` (the initial) | stretched | stretched | **stretched** |
| `object-fit:contain` | `160x40` band, letterboxed | stretched | **letterboxed** |
| `object-fit:cover` | cropped to the box | stretched | **cropped** |
| `object-fit:none` | the `80x20` intrinsic, centred | stretched | **intrinsic** |
| `object-fit:scale-down` (intrinsic smaller) | as `none` | stretched | **as `none`** |
| `scale-down`, a `400x100` picture | as `contain` (`160x40`) | stretched | **as `contain`** |
| `contain; object-position:0% 0%` | band at the top-left | no movement | **top-left** |
| `contain; object-position:100% 100%` | band at the bottom-right | no movement | **bottom-right** |
| `cover; object-position:0% 0%` | the near crop | centre crop | **near crop** |
| `cover; object-position:100% 100%` | the far crop | centre crop | **far crop** |
| `contain; object-position:left top` | as `0% 0%` | no movement | **top-left** |
| `contain; object-position:20px 10px` | shifted `20px/10px`, clipped | no movement | **shifted** |
| `none` on a `200x200` picture | clipped to the box, all green | stretched | **clipped** |
| the same fits on an inline `<img>` | as on a block | stretched | **as on a block** |

## What changed

- `ComputedStyle` carries the two properties: `ObjectFit` (initial
  `fill`) and the `BackgroundComponent` pair for `object-position`
  (initial `50% 50%`) — neither inherited, which the fresh style each
  element starts from already gives them.
- `apply_longhand` has a branch each: the five fit keywords, and
  `object-position` through `parse_background_position`, the grammar
  `background-position` already shares (so `left top`, percentages and
  lengths all parse, and `inherit` takes the parent's answer).
- `place_object_image` in `src/render/PaintCommand.cpp` sizes and moves
  the picture — the offset is the one that places a background's first
  tile, a percentage of the free space, which against `cover`'s negative
  free space aligns near edge, middle or far edge — and both emission
  sites take it: the inline fragment's image and the block image node.
  A fit that overflows the content box pushes a clip around the draw.

## What did not move

`fill` is the initial value and paints the stretch it always did; a
picture nobody fits is the box's own content rectangle; the row's sizing,
percentage-height and ratio rows (Phases 1006, 1375, 1279) are untouched
— `make test` says so at 1224 suites.

## The suite

`tests/suites/1418-object-fit-and-object-position-paint.cpp` — 42
samples, every one Chromium 158.0.0's own pixel measured with
`tools/watch/chrome.sh --files` on 24 December 2026 (five probe pages,
then this page whole), read at each box's own coordinates through
`box_of`. `make test` (1224 suites), `make reftests` (exit 0, the same
40 pre-existing `css-backgrounds` failures), `check_suites.py` and
`make -j1 asan-suite SUITE=tests/suites/1418-…` all green.
