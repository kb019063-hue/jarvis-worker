# Phase 759 — background-origin positions the background image

Task: the `background-origin` item of row 2 of the table, "The vendored reftest
pairs are triaged by hand" (docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md).
Finding 759. The other items stay open: the rest of the `background-clip` pairs
(rounded corners, images in their layers, `text`, blend modes), the 139 pairs
still unread, and the static-position defect below.

`background-origin` was parsed and reflected to script, and nothing read it. A
`url()` background was positioned and sized against the padding box whatever the
property said, so `content-box` and `border-box` origins put the image in the
wrong place.

## What changed

- `include/litebird/css/StyleResolver.hpp`: `enum class BackgroundOrigin { BorderBox,
  PaddingBox, ContentBox }`, and `ComputedStyle::background_origin_layers` (one
  entry per layer, initial `{PaddingBox}`).
- `src/css/StyleResolver.cpp`: `background-origin` reads the same comma-list
  grammar as `background-clip`: `initial` and `unset` restore the padding box,
  `inherit` is refused (the property is not inherited, and the other background
  longhands refuse it too), and an invalid entry drops the declaration.
  The `background` shorthand sets the origin: one box keyword sets the origin and
  the clip; two set the origin then the clip; none resets the origin to the
  padding box.
- `src/render/PaintCommand.cpp`: `emit_background_tiles` takes two rectangles.
  Its sizing (`cover`, `contain`, percentages) and its position are taken from the
  origin box, and its repetition and clip from the background-clip area. The image
  is positioned by the first origin entry, the topmost layer, which is the layer
  the engine paints for a single `url()`.

Note the clip change. The `url()` tiles used to be clipped to the padding box.
They are now clipped to the background-clip area, as the colour already was, so a
dotted transparent border over a tiled image shows the image under it.

## Measured

Reference harness (`make reftests`, the vendored pairs):

| | Before | After |
|---|---|---|
| pairs agreeing | 323 of 502 | 324 of 502 |
| ledger | 179 recorded | 178 recorded (`css3-background-origin-content-box` removed) |

Of the nine `background-origin` pairs, one now agrees. The other eight do not
change, and they fail for two reasons, not this one:

- **The static position.** `background-origin-002`, `-003` and `-005` put a
  container at the origin of the page, where Chromium puts it below the
  paragraph; the image and the red square it must cover move with it. That is the
  task in [absolutely-positioned-boxes-ignore-their-static-position](../tasks/759-absolutely-positioned-boxes-ignore-their-static-position.md).
- **`inherit`.** `background-origin-008` uses `background-origin: inherit`, which
  the longhand refuses. The property is not inherited, so `inherit` must take the
  parent's value; this change does not do that (see the same gap in
  Phase 712).

## Verification

- `make -j2 build/test_suite`, then `background_origin_positions_the_image_in_its_box`
  (`tests/suites/759-background-origin-positions-the-image.cpp`): passes. It checks
  the image's corner at the padding box (4,4), the border box (0,0), the content
  box (8,8), the shorthand's reset, and the shorthand's box keyword.
- `make -j2 test`: exit 0, 767 of 767 engine suites.
- `make -j2 render-conformance`: exit 0. Reftests 74/76 with the two recorded
  failures, 41/41.
- `make -j2 wpt`: exit 0. 9570/9824 subtests; no new unlisted failures.
- `make reference-diff`: exit 0.
- `make reftests-write`: removed the one fixed line, and no other.
- `make -j2 asan-suite SUITE=tests/suites/759-background-origin-positions-the-image.cpp`:
  run after the push (see the pull request).

## Still open

- The static position of an absolutely positioned box with auto offsets (above).
- `background-origin: inherit`.
- Gradients are not positioned by the origin: a gradient paints the padding box
  whatever `background-origin` says.
- Multi-image layers: the image takes the first origin entry, which is the right
  layer only when the image is the topmost.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/render/PaintCommand.cpp`, `tests/suites/759-background-origin-positions-the-image.cpp`,
`tests/wpt-reftests/ledger.txt`, `AGENTS.md` (one new row under row 2),
`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`,
`docs/tasks/759-absolutely-positioned-boxes-ignore-their-static-position.md`,
`docs/findings/759-background-origin-was-parsed-and-never-read.md`
