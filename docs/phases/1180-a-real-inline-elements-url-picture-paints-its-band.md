# Phase 1180: a real inline element's `url()` background picture paints over its band

Task [1106, row 136](../tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md):
a real `<span style="background: url(…) repeat">ab cd ef gh</span>` painted no
`url()` picture at all, on any line, wrapped or not. [Phase 1153](1153-an-inline-boxs-background-is-its-content-area-and-its-gradient-paints.md)
had already carried the *layers* into the fragments' merged style, and
[Phase 1106](1106-a-generated-box-paints-its-background-picture.md) had
painted a generated box's `url()` picture — its images ride in the box's own
style. The gap left was the painter's: a real inline fragment's merged style
is the *enclosing* box's, so it can name no element whose decoded images to
paint, and the line painter only reached the images for a box with no node.

## What was wrong

Measured against Chromium 158 (`build/reference`) on 17 December 2026 at
800x600, the trial pages `/tmp/t1180/pic.html` (a single span), `pic2.html`
(host, wrapped, positioned, `no-repeat`, padded spans), `blocks.html` (the
same as plain block `div`s) and `pic3.html` (the wrapped-and-padded span, a
`background-clip: text` span, and a `25% 75%` span):

- the wrap page: 1,236 differing pixels on `main` (`57654dcc`), every one a
  tile pixel where the browser has the host's cell colour — the picture
  painted nothing;
- `no-repeat` on an inline: the text's own default `repeat repeat` won in the
  tiler, so the single image ran across the whole band instead of standing
  once at the start;
- a positioned `repeat` (inline and block): the tile the position named stood
  at the offset and the band was *not* covered backwards from it — `repeat 8px
  4px` on a 60px box left its first four rows and first eight columns bare,
  where Chromium 158 paints from the box's own edge;
- the padded span: the picture painted the bare content area where Chromium
  paints the padded border box — the top and bottom pads on every line, the
  start pad on the box's first fragment, the end pad on its last.

The `repeat`/`position`/`size`/`attachment` families travelled in the fold
since Phase 1153, but the tiler reads the per-axis repeat *pair* every style
carries, and the fold had not copied it — which is why `no-repeat` did not
hold. And the shared tiler had no phase wrap, which is why positioned `repeat`
left the rows and columns before the offset bare, on blocks as well as
inlines.

## What changed

`include/litebird/layout/LayoutBox.hpp` and `src/layout/LayoutBox.cpp`: an
`InlineFragment` now carries `background_box` — the enclosing inline box whose
background its merged style carries (`collect_items`' fold sets it only where
it applies the box's background, and copies the eight tiler families into the
merged style: `background_layers`, `image_layers`, `has_background_image`,
`position_x/y_layers`, `size_layers`, `repeat_layers`,
`repeat_axes_layers`, `attachment_layers`). A real `<span>`'s text fragment
has `background_box` set; a generated box's fragment has it null and its
images in its style (`box_background_images(style)`, Phase 1106) — that is
how the painter tells the two apart. `InlineItem::background_box` mirrors it
through the fold.

`src/render/PaintCommand.cpp`, the line-fragment painter:

- a pre-scan builds `real_first_fragment` / `real_last_fragment` maps over the
  line's fragments, and per line the fragments that share a `background_box`
  and a `style->has_background_image` merge into one `RealRun{box, band,
  first, last}` — the band is the union of their `inline_content_area`s, the
  box that wraps carrying its picture on from one line to the next;
- the band widens by the padding: `grow_l`/`grow_r` slice (the start pad on
  the first fragment, the end pad on the last — `box-decoration-break:
  slice`), but `grow_t`/`grow_b` are unconditional, so the vertical pads stand
  on every line's band, and a wrapped padded span's lines overlap there;
- `paint_real_pictures` reads each fragment's `first`/`last` from the maps and
  paints the box's images (`box_background_images(*frag.background_box)`) over
  a `part` widened by the fragment's own pads, through `emit_background_tiles`
  with `box_on_line` the rounded band — the same geometry a generated box uses,
  only the images come from the named element now;
- `emit_background_tiles` gains the phase wrap (below).

`emit_background_tiles`: after the round overriders, a positioned `repeat`
wraps its phase — `if (repeat_x && axis_x == Repeat && step_x > 0 &&
origin_x > positioning.x) first_x -= ceil((origin_x - positioning.x) / step_x)
* step_x;` and the same for `y` — and the walkers consume the wrapped
`first_x`/`first_y` (`start_x = placed_x ? first_below(first_x, step_x,
clip.x) : first_x`). A positioned `repeat` now covers the whole positioning
area, however far in the positioned tile sits, on blocks and inlines alike.

## Held against the browser

- `pic.html`, `pic2.html` (host, wrapped, positioned, `no-repeat`, padded),
  `blocks.html`: every flat tile pixel matches Chromium 158.0.0, 0 differ,
  on 800x600 trial pages rendered through Puppeteer on 17 December 2026
  (`/tmp/t1180/shot.cjs`); `pic3.html`'s wrapped padded cell matches over its
  content window (the `clip: text` and `25% 75%` cells are below);
- `tools/conformance/diff_render.py` before `179ab4d` (the claim commit's
  main tree) and after: **78 pages, 0 differ, 0 errors, tolerance 0** — the
  whole `inline-*` family among them, and nothing lost;
- all 1066 engine suites pass on the tree, the new one among them; the new
  suite under the sanitizer, alone, clean.

## Still open

- a real inline element's `background-clip: text` paints the bare band where
  Chromium 158 paints the picture through the glyphs — the block path already
  clips to text (`PushTextClipCommand`/`text_clip_runs`), deferred to a row
  of its own;
- `background-position: 25% 75%` on a band whose width lands on a fraction of
  a pixel leaves the tile's origin on a fraction too; Chromium 158 antialiases
  the tile's fractional edges and the engine snaps to whole pixels — and the
  same rasterizer property shows on a plain block, so it is not an engine bug.
  Both are recorded as findings, not regressions of this phase.
