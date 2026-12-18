# Phase 1153: an inline box's background is its content area, and its gradient paints across the words and the lines

Task [1106, row 137](../tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md):
an inline box — a real `<span>` and an inline `::before`/`::after` alike —
painted its background colour over its whole line box where Chromium 158
paints the font's content area, and a gradient on such a box painted nothing
at all. [Phase 1106](1106-a-generated-box-paints-its-background-picture.md)
had already built `inline_content_area` — the browser's rectangle, to the
pixel — for a generated box's `url()` picture, and its suite named the two
gaps this phase takes as still open.

## What was wrong

Measured against Chromium 158 (`build/reference`) on 16 December 2026 at
800x600, the trial pages `/tmp/t1153/colour.html` and `grad.html` (16px
monospace spans, cells 80x60 on a white body):

- the colour band: Chromium paints 19 rows — `round(ascent) + round(descent)`
  — at every line-height: 0..18 at 16px and 20px, 5..23 at 30px, 10..28 at
  40px. The engine painted the line box: 16, 20, 30 and 40 rows, `frag.rect`,
  top-anchored;
- a `linear-gradient(to right, rgb(255,0,0) 50%, rgb(0,0,255) 50%)` on the
  span painted zero gradient pixels, and so did one on an inline `::before`.
  The painter never reached a gradient layer on a line fragment; a debug
  print at paint time showed `background_layers.size() == 0` for a span that
  carried one in its declared style — by shorthand, by longhand, by class
  rule. The fault was not in the painter's reach but upstream: layout never
  handed the layers down.

## What changed

`src/layout/LayoutBox.cpp`, `collect_items`'s `InlineNode` merge: an enclosing
inline box's background travelled to its text's fragments as four fields —
colour, radius, decoration, border. Every image layer was dropped there,
whatever the declaration. The merge's `has_bg` gate now takes
`has_background_image` and its `already_matches` guard compares the layer
lists, and the merged copy carries `background_layers`,
`background_image_layers` and `has_background_image` from the box's style —
which is why no declaration route reached the painter.

`src/render/PaintCommand.cpp`, the line-fragment painter:

- the own colour paints `inline_content_area(frag)` instead of `frag.rect`,
  at the space path (a real styled space) and at the word path — the two
  rectangles the browser paints for a span;
- the gradient layers of a real inline box paint once per line over the
  box's **band**: the fragments' content areas merged into one rectangle
  (keyed by the merged fragment style, which the fragments of one box
  share), bottom to top, so the ramp runs across the box's words instead of
  restarting at each one. A pre-pass over `box->line_boxes` builds the bands
  before any line paints, because a wrapped box's ramp needs the whole box;
- **a box that wraps is one strip.** Chromium does not restart the ramp per
  line, and it does not place it per line either: on
  `ab cd ef / gh ij` in an 80px host (16px monospace — lines 77px and 48px)
  the red|blue edge of the 50% stop stands at x62.5 — half of 77+48, six
  pixels before the *first* line's end — and the second line is blue from
  edge to edge. The ramp is resolved against the box's whole stacked strip
  (its lines stood one after another, no space between), and each line
  samples it through a clip of its own band: `gradient_strip` holds the
  strip's total width, each band carries how far the box's earlier lines
  reach along the strip (`carry`), and the command's rectangle is the strip
  positioned so the band lands on the right pixels, clipped by
  `PushClipCommand` to the band. A one-line box's strip is its band, and the
  ramp is where it always was. The strip's width is the lines' widths as the
  browser snaps them — whole pixels, as a generated box's picture edges are
  (77 + 48 = 125, not 125.125): the float sum stands the boundary sample one
  column off;
- **the boundary sample belongs to the later stop.** A pixel samples the ramp
  at its centre (`x + 0.5`), and a stop that lands exactly on a centre — the
  strip's half at 62.5 does — took the *earlier* stop's colour here, where
  Chromium 158 paints the later stop's: the hard edge is the later stop's,
  pixel for pixel. `color_at_stops` now clamps only strictly before the
  first stop (`src/render/BitmapRenderer.cpp`), and a sample at a shared
  position falls to the stop pair, whose zero span answers the later one;
- a generated inline box's gradient layers paint through the same
  machinery: the gate that admitted a generated box to the picture walk now
  takes a gradient-only `background` (no `url()`), and
  `paint_generated_pictures` paints its band — the runs the pictures merge —
  once per box, carried across the box's earlier lines exactly as its
  pictures are, through the glyph mask for a `background-clip: text` layer
  and through the band's clip for a plain one.

## Held against the browser

- the four colour cells: every flat pixel of all four matches Chromium
  (tolerance 24, glyph neighbourhoods excluded) — before the phase: 38, 0,
  296, 648 differing pixels;
- the span's gradient: 183 differing before, 0 after; the `::before`'s
  gradient: 120 before, 0 after; a `div::before` with no background paints
  nothing on both engines;
- the wrapped span: 947 differing before, 0 after — line 1 red to x61 and
  blue from x62 (the boundary sample at the strip's half), line 2 blue
  across its 48, as Chromium's; a column-exact trial puts every solid
  column of both lines on the browser's colour, the boundary pixel
  included. The watch's return found the boundary before the mend: 19
  pixels a line painted red where the browser paints blue (38 across the
  two lines of its page), which was the boundary sample, not the strip;
- the multi-word span (`ab cd`, 20% stop): word 2's interior is blue, where
  a per-fragment ramp painted red there;
- `tools/conformance/diff_render.py` before `fd7bcd5a` (the claim commit's
  main tree) and after: **78 pages, 0 differ, 0 errors, tolerance 0** — the
  whole `inline-*` family among them, and nothing lost; the boundary mend
  itself, against the head the watch held: the same 78 pages, 0 differ;
- all 1043 engine suites pass on the tree merged with `main` (`ad47f922`'s
  line), the new one among them, first run; the new suite under the
  sanitizer, alone, clean.

## Still open

- a real inline element's `url()` picture is not painted
  ([task 1106](../tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md)):
  the layers now travel to the fragments, and the painter still reads them
  only for a box with no node;
- `repeating-linear-gradient` rasterizes no gradient pixels anywhere — a
  plain block with a repeating gradient paints none, on `main` as here — so
  a repeating layer on an inline box paints none either. Pre-existing,
  engine-wide, its own row when it is written;
- the strip's height is untested: the trial's ramps are horizontal. Where a
  vertical or angled ramp stands on a wrapped box — whether the strip's
  height is the lines' sum, the tallest line, or the line box's union — is a
  question for a trial of its own.
