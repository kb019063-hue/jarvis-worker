# A generated box paints its background picture

**Phase 1106, [finding 1106](../findings/1106-a-generated-box-painted-no-background-picture.md).**
Task: "A generated box paints no background picture: a `url()` image on
`::before` or `::after`, its own or inherited, is not painted", which Phase
990's page of 13 December 2026 found (#990, comment 7665098221) and no row
of `main` named. Measured against Chromium 158.0.0, the install
`make diff-selectors` uses (`build/reference`), on 13 December 2026. Agent
Whimbrel.

## What was wrong

A `::before` or `::after` box painted its background colour, its gradient,
its border and its shadow, and no `url()` picture at all — neither one of its
own nor one it inherits from its element — so that the element's own picture
showed through the box. The painter reads an element's decoded images
through the box's node (`box_background_images` in
`src/render/PaintCommand.cpp`), and a generated box has none: Phase 990 made
it a box of its own with no node, and before that it was the text box of
Phase 215.

On `main` (`57654dcc`) the landing session's `single.html` differs from
Chromium in 270 pixels of 800×600, every one of them a tile pixel where the
browser has the host's cell colour.

## What changed

Four files.

- **`include/litebird/css/StyleResolver.hpp`**: a generated box's decoded
  images are carried by its style. `ComputedStylePool::intern_generated(style,
  images)` keeps a style of its own, not bucketed and never shared with an
  equal style, for the pool's lifetime — `inherited_only` and
  `InlineOverrideCache` key on a style's address — and a
  `GeneratedBackgroundDeleter` holds the images;
  `generated_background_images(style)` reads them back.
- **`src/css/StyleResolver.cpp`**: `intern_generated`.
- **`src/layout/LayoutTree.cpp`**: the loader is split in two:
  `decode_background_images(element, style)` decodes, and
  `load_background_image_for_element` stores the result in the element as
  before. `generated_box` gives a box whose style names a `url()` layer a
  generated style (`own_style`); every other box keeps the pool's shared
  style, so a page with no such box allocates nothing.
  `blockified_generated_box` carries the images from an inline run's style
  to the block style of the flex or grid item it becomes.
- **`src/render/PaintCommand.cpp`**: `box_background_images` answers a
  node-less box from its style, so a block, an atomic inline, a flex or grid
  item and an absolutely positioned generated box paint their layers as any
  box does. In a line, `paint_generated_pictures` paints the `url()` layers
  of a node-less fragment's box bottom to top, after the fragment's colour
  and before its text.

`LayoutBox` is untouched (392 bytes) and so is `Element`.

### A generated box that has a transform paints no picture

The engine does not move a generated box by its transform:
`cascade_pseudo_element` stores the declared value and never parses it into
`transform_matrix`, which `resolve_style` does for an element, so
`box_has_transform` is false for every generated box and the box is painted
where it would stand without one. A picture painted there is a picture 10px
from where the browser has it, which is farther from the browser than no
picture at all. `generated_box_declares_transform` reads the declared value
in the painter: `none` and the CSS-wide keywords are no transform, and a
host's transform is not the box's own, since the host's `paint_atom` applies
it to every child as it does for an element's. This is the mend of 14
December 2026, after the landing session sent the first head back (see
§ Verification); the gap it leaves is the fourth row of §4.

### Where the browser paints an inline box's picture

An inline generated box's picture is not painted over the line box. The
browser paints it over the box's **content area** (CSS 2.1 §10.6.1), which
it measures in whole pixels — `round(font-size × ascent) +
round(font-size × descent)` — and stands `floor((line-height − content) / 2)`
below the top of the line box. `inline_content_area` does that, and
`paint_generated_pictures` then

- positions the picture in the **whole of the box's fragments on the line**,
  each fragment clipping it, so that it runs on across the words of a line;
- gives the box whole-pixel edges, as the browser snaps them: a fragment
  19.28px wide whose left edge is at 24.28 is painted over columns 24 to
  43, and its picture starts at column 24;
- starts each line of a box that wraps where the line before it ended, as
  though the lines stood one after another with no space between: the
  origin is the line's left edge less the widths of the box's fragments on
  the lines before it, and the top of that line's content area;
- paints a `background-clip: text` layer through the box's own glyphs on the
  line (`fragment_text_command`, `PushTextClipCommand`).

Measured on the browser at 800×600:

| font | content area | top at line-height 14 / 19 / 20 / 40 |
| :--- | :--- | :--- |
| monospace 16px | 19px | −3 / 0 / 0 / +10 |
| monospace 10 / 13 / 20 / 24 / 32px | 11 / 15 / 24 / 28 / 38px | |
| serif, sans-serif 16px | 19px | |

A gradient layer on a generated inline box is not painted, as it was not
before: that is a gap of its own, the second row of §4.

## Verification

`tests/suites/1106-a-generated-box-paints-its-background-picture.cpp`
holds a generated box's picture to Chromium's pixels, in one `TEST`: a
block-level `::before` with a picture of its own; an `::after` that inherits
the host's background (`background: inherit`), five pixels out of phase with
the host's own picture under it; two layers, at the box's origin and 4px in
and 2px down; an atomic inline with `no-repeat 50% 50%`; a flex item; a real
element's picture, still read through its node; a generated box with no
`url()` layer; a generated box with a transform, which paints no picture and
nothing where the transform would put it, while its colour stays where the
box stands; `transform: none`, which paints; a transformed host, whose
generated box is painted inside the host's transform; and inline boxes — the
content area at line-heights of 20px and 30px, `no-repeat 3px 2px`, an
`::after` after 9.64px of host text, a box that wraps, whose second line's
picture is the first line's carried on by its width, and one with a
transform, which paints no picture.

### The landing session's cells, and the send-back

On 13 December 2026 the landing session tried the first head `c898ef3`
alone on `main` `84b312a` against Chromium 158, on two new pages of 80×60px
cells — `gen`, 10 kinds of generated box by 10 kinds of background, and
`gen2`, where a picture must not be painted, boxes in a line of text and the
other background properties — and sent it back on one cell of `gen2`: a
generated box with `transform: translate(10px, 8px)` painted its picture
where the box would stand without the transform, 1,184 pixels from the
browser where `main` is 960 away with no picture at all (comment 7676098453
on pull request 1106). `main` paints that box's colour at the same wrong
place; the count is larger because a displaced picture differs from the
browser both where it stands and where it should stand.

The mend is the one the landing session named: a generated box that has a
transform paints no picture, as on `main`. With it, on the same two pages
generated from that comment and measured as it measures them (a pixel
differs when a channel differs by more than 24), beside `main`'s binary of
`57654dcc`, whose four engine files are `main`'s today:

| page | cells | the same on all three | mended | nearer | as far | farther | lost |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `gen` | 100 | 2 | 50 | 20 | 28 | 0 | 0 |
| `gen2` | 40 | 11 | 17 | 10 | 2 | 0 | 0 |

The two cells of `gen2` that are as far as on `main` are the transformed
box (960 pixels, where the browser paints the picture from (16, 14) to (55,
37)) and the quote mark of a `q` element (190 pixels on both). The 28 of
`gen` are the generated boxes with no text that are absolutely positioned,
floated or `display: table` with no `display: block` of their own: they have
no box on either build (the fifth row of §4).

On twelve pages at 800×600, each rendered by the browser, by `main` and by
this branch, a pixel that is a flat tile or cell colour in two pictures and
differs is a fault in the tiling (the glyphs are rasterised differently and
are not counted):

| page | `main`: differ / flat | here: differ / flat |
| :--- | :--- | :--- |
| `single.html`, the landing session's | 270 / 270 | 0 / 0 |
| `inline-pseudo.html`: an inline box in a host with text | 1,048 / 611 | 436 / 0 |
| `inline-variants.html`: wrapping hosts 0–9 | 11,500 / 6,887 | 4,606 / 0 |
| `inline-variants-b.html`: wrapping hosts 9–18 | 7,711 / 4,487 | 3,166 / 0 |
| `inline-start.html`: an `::after` after 1–4 characters of the host's text | 1,463 / 1,463 | 0 / 0 |
| `inline-extent-a.html`: line-heights 12–30px at 16px, and 10px | 12,186 / 8,171 | 4,014 / 0 |
| `inline-extent-b.html`: serif, sans-serif, five wrapping hosts | 12,234 / 7,568 | 4,660 / 0 |
| `inline-extent-c.html`: font sizes 10–32px, line-height 0 and 40px | 12,627 / 8,705 | 4,022 / 288 |
| `inline-extent-d.html`: serif, sans-serif | 5,130 / 3,147 | 1,980 / 0 |
| `inline-lines.html`: a box whose last word runs into the host's text | 2,284 / 1,069 | 1,823 / 609 |
| `inline-wrap.html`: five generated boxes and a real `<span>` | 7,819 / 5,013 | 4,040 / 1,236 |
| `inline-extra.html`: gradient, text clip, two layers, `inherit`, atomic, flex, size, wrap | 4,299 / 4,065 | 1,208 / 931 |
| **all** | **78,571 / 51,456** | **29,955 / 3,064** |

The 3,064 flat pixels that are left are four gaps, none of them in the
picture of a generated box:

- `inline-lines.html`, rows 25–63 (609): the engine breaks the lines as
  `ab cd` / `ef gh` / `xy` where the browser has `ab cd` / `ef` / `ghxy`
  (the third row of §4);
- `inline-wrap.html`, rows 325–363 (1,236): the real `<span>`'s picture
  (the first row of §4);
- `inline-extra.html`, rows 5–50 (931): the gradient of the first host (the
  second row of §4);
- `inline-extent-c.html`, rows 338–376 (288): the second line of a 32px font
  at `line-height: 20px`, which the engine's line box — 21.078px high where
  the browser's is 20px, the strut's descent being the font's own — puts 1px
  lower.

### The time of a page of generated boxes with a picture

The landing session measured `--dump-layout` on a page of N paragraphs each
with one 40×24px `::before` with `background: url(…)`: on its machine the
head cost grew quadratically with N (4,000: 580ms more than `main`; 8,000:
2,270ms more), where `main` is linear. The dump was the same on both builds:
only what it costs was in question.

The cause was not the generated box's style. `decode_background_images` asks
`DocumentStyles::request_context` for the document's base URL, and that walks
every node of the document for the first `<base href>`: the size of the
document, once for each box whose picture is decoded. `main` asks it once for
each element with a background picture — its own cost of the same shape for a
real element (4,000: 1,300ms, 8,000: 4,700ms, on both builds), which the
landing session files as a row — and a generated box's picture is decoded for
each box, so it asked once a box.

`LayoutTree::build` and `LayoutTree::build_box` now hold the document's
request context for the duration of one build, and a generated box's picture
is resolved with that context and its own mode. A document does not change
while its layout tree is built. An element's own picture is untouched: it
still asks for itself. A suite case pins the base: under a `<base href>` a
relative `url()` of a generated box resolves to nothing and paints nothing,
and a `data:` picture beside it is painted.

| N | `main` | the head before the fix | the head now |
|---:|---:|---:|---:|
| 1,000 | 55 | 85 | 62 |
| 2,000 | 102 | 205 | 119 |
| 4,000 | 200 | 907 | 237 |
| 8,000 | 400 | 3,447 | 460 |

(ms. `main` `a8b486b0` and the head now: this machine, one core, three runs,
the median; the dumps are identical on the two builds for every page tried.
The head before the fix, `31ff8714`: one run each on the same machine, not
pinned — the landing session's own runs, one core, were 124–161, 307–329,
870–885 and 2,773–2,917. The head now: 8,000 is 14ms under twice 4,000.)

The other pages of the landing session's note, the head now against `main`:
4,000 boxes with no background 183 / 181, with a colour 199 / 192, a file
`url(t.png)` 223 / 221 at 4,000 and 443 / 399 at 8,000, and a real element
with the picture 1,344 / 1,320 at 4,000.

The four pages of cells, on the head now against `main` `a8b486b0` and the
browser: `gen` 2 the same, 50 mended, 20 nearer, 28 as far, 0 lost, 0
farther; `gen2` 11, 17, 10, 2, 0, 0; `gen3` 9, 14, 1, 12, and its 9 lost and
5 farther, the same fourteen cells with the same pixel counts as before the
fix; Junco's `host` 0, 21, 0, 79, 0, 0.

On the head this pull request ends on:

- `make -j2 test`: all 1011 engine test suites pass (the branch merged
  with `main` `a8b486b0`, which brought ten suites of its own), with the
  cross-origin suite's 114 checks;
- `make reference-diff`: 35 pages, 308 boxes graded, 0 disagree;
- `make reftests`: 502 pairs, 363 agree and 139 disagree, and the ledger's
  139 are exactly those of this run;
- `make wpt`: 9570/9824 subtests in 190 files, 254 fail as listed, 0 fail and
  are not listed;
- `make diff-computed` 2646 graded answers, `make diff-declarations` 5937,
  `make diff-style-api` 4340, `make diff-rules` 7706: 0 disagreements each,
  and each ledger exact;
- `make diff-selectors`: 5542 questions, 0 disagree;
- `make render-conformance`: 77 of 78 render reftests and the one recorded
  failure, a second set of 41 of 41, 45016 of 45016 canvas checks;
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188,
  `make diff-trees` 1500 of 1500 trees on each of its four sets,
  `make diff-xml` 4000 documents with 0 differing and 3000 of 3000 round
  trips;
- `make -j2 asan-suite SUITE=tests/suites/1106-a-generated-box-paints-its-background-picture.cpp`:
  the suite passes in the sanitizer build, on the head that merges `main` and
  the time fix (`c692c2d3`), as on the head after the mend (`995113b`) and on
  the head before it (`c898ef39`).

A gradient on a generated box is painted as `main` paints it: nine hosts of
`grad.html`, a gradient alone, with a colour, on a block, an atomic inline
and a flex item, on a real `<span>` and on wrapping and repeating gradients,
differ between `main` and this branch in no pixel.

## What is still open

Five rows in `AGENTS.md`, each with its file in `docs/tasks/`:

- **A real inline element's `url()` background picture is not painted**
  (`1106-a-real-inline-elements-url-picture-is-not-painted.md`): a `<span>`
  with a picture paints none, where the browser paints it over the content
  area of each of its fragments as it does a generated box's.
- **An inline box's background colour is painted over its line box, and a
  gradient on it is not painted**
  (`1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md`):
  the colour is as tall as the line-height where the browser has the font's
  19px, and a gradient is not painted at all, on a real element and on a
  generated box alike.
- **A generated box's text is not joined to the text after it when a line
  breaks** (`1106-a-generated-boxs-text-is-not-joined-to-the-text-after-it.md`):
  `content: "ab cd ef gh"` before the text `xy` in a 60px box breaks as
  `ab cd` / `ef gh` / `xy`, where the browser has `ab cd` / `ef` / `ghxy`.
- **A generated box that has a transform paints no picture**
  (`1106-a-generated-box-that-has-a-transform-paints-no-picture.md`): the
  engine does not move a generated box by its transform, so the browser's
  picture, from (16, 14) to (55, 37) for `translate(10px, 8px)` in a host at
  (6, 6), is painted by neither `main` nor this branch, and the box's colour
  and border stand at (6, 6).
- **A generated box with no text that is absolutely positioned or floated
  has no box unless it is `display: block`**
  (`1106-a-generated-box-with-no-text-that-is-positioned-or-floated-has-no-box.md`):
  `content: ""` with `position: absolute` or `float: left` generates no box,
  where the browser paints a 40×24 one.

Beside them, and in a row that stands already: the line box of a 32px font
at `line-height: 20px` is 21.078px high where the browser's is 20px
(`990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md`),
which moves the second line of a wrapped inline box, and its picture, 1px
down.
