# Phase 741 — background-clip's initial value paints the border box

Task: row 2 of the table, "The vendored reftest pairs are triaged by hand"
(docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md), its
`background-clip` item. The `background-origin` item (7 pairs), the 139 pairs
still unread and the other still-open items stay open. Finding 741.

`background-clip` was parsed and reflected to script, and nothing read it. A
background was painted in the padding box, whatever the property said. On the
reference page `css-backgrounds/background-clip-002.html` a green box has a 10px
dotted transparent border over a red box, and the page passes only when no red
shows. Here the red showed through the border: a 10px ring, not the one pixel the
row described.

## What changed

- `include/litebird/css/StyleResolver.hpp`: `enum class BackgroundClip { BorderBox,
  PaddingBox, ContentBox, Text }`. `ComputedStyle` holds the list as
  `background_clip_layers` (one entry per layer, initial `{BorderBox}`) and the
  layer count `background_image_layers`.
- `src/css/StyleResolver.cpp`:
  - `background-clip` reads a comma list. An entry that is not a box keyword
    drops the whole declaration, as an invalid value does. `initial` and `unset`
    restore the border box; `inherit` is refused, as for the other background
    longhands, because the property is not inherited.
  - `background-image` records its layer count: the top-level commas plus one,
    counted outside parentheses (`split_top_level_commas`).
  - The `background` shorthand sets `background-clip` to a box keyword it finds,
    and to `border-box` otherwise, which is the reset the shorthand owes.
- `src/css/CssParser.cpp`: the keyword check for `background-clip` and
  `background-origin` examines each comma item. It checked the whole value as one
  keyword, which dropped every list before the cascade saw it.
- `src/render/PaintCommand.cpp`: the solid colour and the gradient paint the rectangle
  of the bottom-most layer's entry: the border box, the padding box, or the content
  box. The entry is `layers[(count − 1) mod entries]`. `text` paints the padding
  box, as before. The content-box radius is the outer radius less the largest
  border-plus-padding inset.

## Measured

Reference harness (`make reftests`, the vendored pairs of `tests/wpt-reftests`):

| | Before | After |
|---|---|---|
| pairs agreeing | 313 of 502 | 323 of 502 |
| ledger | 189 recorded | 179 recorded (10 removed, 0 new) |
| `background-color-clip` | agreed | agreed (after the list fix below) |

The ten pairs that now agree: `background-clip-002`, `-003`, `-005`, `-007`,
`-009`, `-010`, `-color`, `-content-box-001`, `background-position-subpixel-at-border`
and `css3-background-clip`. `make reftests-write` removed exactly those ten lines.

The first version of this change regressed `background-color-clip.html`. Its clip
list has three entries over two layers, and the parser dropped the list whole, so
the border box was painted where the reference paints the content box. The
bottom-most layer rule and the list check above are the fix for it.

## Verification

- `make -j2 build/test_suite`, then `background_clip_initial_value_paints_the_border_box`
  (`tests/suites/741-background-clip-initial-value-paints-the-border-box.cpp`):
  passes. The pre-fix engine painted the 110px padding box where the first
  assertion wants 130px. That is what the reference render showed, but the suite
  was not run against the old build.
- `make -j2 test`: exit 0, 759 of 759 engine suites.
- `make -j2 render-conformance`: exit 0. Reftests 73/75 with the two recorded
  failures, 41/41.
- `make -j2 wpt`: exit 0. 9570/9824 subtests; no new unlisted failures.
- `make reference-diff`: exit 0.
- `make reftests`: exit 0, 179 recorded, exactly those that disagree.
- `make -j2 asan-suite SUITE=tests/suites/741-background-clip-initial-value-paints-the-border-box.cpp`:
  run after the push (see the pull request).

## Still open

- **Background images** (`url()` and gradient layers, the tiles of Phase 662) still
  paint in the padding box. The clip is not applied to them.
- **Rounded corners.** The content-box radius is an approximation: the inset is the
  largest of the four sides, not the per-corner geometry. Several
  `background-clip-*-with-border-radius` pairs still disagree.
- **`text`** paints the padding box rather than only the glyphs.
- **`background-origin`** is not read at all (the seven pairs of the row).
- **Blend modes** (`background-clip-border-area-and-blend-mode`,
  `background-clip-text-and-blend-mode`) are not in this change.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/css/CssParser.cpp`, `src/render/PaintCommand.cpp`,
`tests/suites/741-background-clip-initial-value-paints-the-border-box.cpp`,
`tests/wpt-reftests/ledger.txt`, `docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`,
`docs/findings/741-background-clip-was-parsed-and-never-read.md`
