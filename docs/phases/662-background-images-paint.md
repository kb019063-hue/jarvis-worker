# Phase 662 — url() background images paint

Finding 662. `background-image: url(...)` was parsed since the gradients
landed — `ComputedStyle::has_background_image` was set, the gradient field
cleared — and painted by nothing: the background paint site asked only for
`background_gradient`, so the painter's answer to every bitmap background on
the web was white. ROADMAP row 8 said it in one line: "CSS
`background-image: url(...)` is not painted (`linear-gradient` backgrounds
are)". Nothing in the tree measured a bitmap background, because there was
nothing to measure.

## Three pieces, each useless alone

**The parser keeps the URL.** `ComputedStyle` gains `background_image_url`
plus the three longhands that place it: `background-repeat`
(`Repeat`/`RepeatX`/`RepeatY`/`NoRepeat`, with the two-token forms
`repeat no-repeat` and `no-repeat repeat` folded into the axis keywords),
`background-position` (two components, each a percentage of the free space —
the keywords are 0% / 50% / 100% — or a px length; `top`/`bottom` first means
y-then-x, as the grammar orders it), and `background-size` (`auto`, `cover`,
`contain`, or one/two explicit components where `auto` keeps the aspect
ratio). The `background` shorthand needed no new parsing: its expander
already split color and image into the longhands and *silently dropped* the
repeat keywords — `background: #fff url(x) no-repeat` tiled. The expander now
emits `background-repeat` and the `cover`/`contain` size keywords; the
shorthand's position/size component pairs are the row's remaining item.

**Layout loads the bytes through the element.** `LayoutTree::build` asks, for
every element whose style names a `url()` image, a new
`load_background_image_for_element`: a data URI is its own bytes and its own
cache key; anything else is resolved against the document, fetches under the
same budget guard as an `<img>`, and shares the document image cache with
`<img>` of the same URL — one download, one decode. The answer lands in the
element's `Rare` slot (the Phase 653 pattern: boxes are rebuilt on every
relayout and must not restart what they carry; almost no element has a
background image, so `LayoutBox` pays nothing and its 400-byte guard holds).

**The painter tiles.** `emit_background_tiles` computes the drawn tile size
(`auto` is natural; `cover` the larger ratio; `contain` the smaller; explicit
components resolve percentages against the area and `auto` against the image's
aspect), the first tile's offset (a percentage of the free space — area minus
tile — or a px length), and stands tiles at that origin plus every multiple of
the tile in each repeated axis, backwards and forwards, with guards against a
degenerate one-pixel image under `cover`. The whole emission is wrapped in one
`PushClipCommand` carrying the box's `border_radius`, so tiles clip to the
background area and its corner curves; each tile is an ordinary
`DrawImageCommand`, and the renderers below needed nothing.

## Verification

- **The suites**, `tests/suites/662-*.cpp` (new, seven files, one `TEST`
  each, per the suite-per-file rule): the fixtures are 2×2 PPM images in data
  URIs — `ImageDecoder` decodes P6 without a library — and the assertions
  hold the pixels to the byte: natural-size tiling with an edge-clipped tile; `center`/`right
  bottom`/`1px 2px` positions over a color behind; `100% 100%`, `cover`
  (the area clips the scaled tile's bottom half), `contain` (the ratio
  smaller, the row tiled); `repeat-x`/`repeat-y` single-axis fills; the
  shorthand painting color, image and repeat together; the element slot
  shared between two divs of one URI and kept across a rebuild; `none`
  clearing, the linear-gradient path untouched, a non-decodable URI painting
  nothing, and rounded corners clipping the tiles.
- **The red check**: with only the paint emission stashed — parser, loader
  and slot all in place — the suite fails at its first pixel assertion
  (`get_pixel(0, 0) == kRed`). Restored, all green.
- `make -j2 test`: **689/689** engine suites and **114/114** cross-origin
  checks. `make js-conformance`: **1,153/1,158**. `make dom-conformance`:
  **678/678**. `make wpt`: **9,570/9,824**. test262: **15,408/15,686**. All
  unchanged or green.

## What this is not

`radial-gradient()`, `conic-gradient()` and `repeating-linear-gradient()` are
still accepted-as-`background-image`-and-not-painted (unchanged, and still
recorded); `background-clip`, `background-origin`, `background-attachment`
and multiple background layers are unparsed; the shorthand's position/size
pairs (`background: url(x) center / cover`) are dropped by the expander as
before; the painting area is the padding box for both origin and clip, where
CSS paints into the border box by default — visible only under opaque
borders, and recorded as the row's next item. Image scaling stays the
nearest-source-px mapping every image paint uses (`image-rendering` and
bilinear backgrounds are row 55's); a table column or column group's
`background-image` paints nothing (their early return predates this phase).
