# Phase 567 — the ring follows the box's corner radius

**Finding:** [`docs/findings/567-the-ring-was-square-on-a-round-box.md`](../findings/567-the-ring-was-square-on-a-round-box.md)

`border-radius` has rounded a background since finding 156, and a clip since
the same phase. The border band and the outline ring never looked at it:
`DrawBorderCommand` carried a `border_radius` field, `PaintCommand.cpp` filled
it in from the used style for the border, and `BitmapRenderer` ignored the
field entirely. So a box drew a rounded background and a square ring around
it — and worse, at a large radius the border band painted back the four
corners the background had just cut away.

Phase 202 put the outline ring on the page and row 46 of "Open tasks" has
recorded the square corner in its "Still open" clause ever since. Phase 512
gave the band its ten styles and left the same clause. This phase closes it.

## What was wrong

```
PaintCommand.cpp      ring.border_radius  <- never assigned
BitmapRenderer.cpp    DrawBorderCommand   <- never read arg.border_radius
```

The band painters (`paint_h`, `paint_v`) are rectangles. Even reading the
radius in the command would not have been enough: four rectangles cannot
describe a ring whose corners are quarter-arcs, because the piece of the band
between the two arcs at a corner is outside both.

## What changed

- **The ring takes the box's curve** (`src/render/PaintCommand.cpp`): the
  outline command's `border_radius` is
  `border-radius + outline-offset + outline-width`. An outline sits
  `outline-offset` outside the border box and is `outline-width` thick, so
  its *outer* edge is that far out; growing the radius by the same amount
  keeps the ring concentric with the box's corner instead of square-cornered
  a few pixels further out. `border-radius: 0` still yields a square ring
  (CSS UI 4 §7.3 leaves the ring's shape to the border's).
- **The band is trimmed to the annulus** (`BitmapRenderer::set_pixel`): while
  a `DrawBorderCommand` with a radius is painting, a `RingMask` in the
  renderer answers, per pixel, "inside the outer rounded box and outside the
  inner one", with the same `rounded_box_sdf` the background fill and the
  clip use. A pixel on either curve keeps the fraction of its alpha that is
  inside, so the band's edges are anti-aliased exactly as the background's
  are — the two curves land on the same pixels. The inner box is the border
  box inset by the edge widths, its radius `border-radius - border-width`
  floored at zero (CSS Backgrounds 3 §5.2).
- **Four corner caps** (`src/render/BitmapRenderer.cpp`): the mask trims the
  rectangles but cannot add what they never covered, so the corner square the
  curve reaches into is painted once per corner, less the part the two bands
  at that corner already laid down (so a translucent `border-color` is not
  painted twice), and the mask cuts it to the annulus. Each cap takes its
  horizontal edge's colour and flat tone — the edge that owned the corners
  before this phase.
- Because the shape is applied in `set_pixel` rather than in each style, all
  ten `border-style`s follow the curve: `dotted`, `dashed`, `double` and its
  gap, `groove`/`ridge`, `inset`/`outset`. The terminal backend is unchanged:
  it draws glyphs, and a cell has no sub-cell curvature to give.

## The suite

`tests/suites/567-outline-ring-follows-the-radius.cpp` renders boxes to a
`BitmapRenderer` and reads pixels:

- a 4px ring on a `12px` rounded box: its square corner is white, its
  straight runs are painted, its diagonal band (between the two curves) is
  painted, the box's inside is not;
- the square control: the same declarations without a radius keep all four
  corners of the ring;
- `outline-offset: 4px`: the band moves out and its curve grows with it, so
  the outer corner is still clear and the gap between ring and box is
  unpainted;
- a `6px` border on a `20px` radius: nothing outside the outer curve, the
  straight bands full width, the diagonal band painted between the two
  curves, the padding box clear;
- a border wider than the radius (`10px` on a `4px` radius): the inner curve
  has no radius left, so the band is the outer curve alone and the middle is
  a rectangle;
- an outline on a box with no border still paints, and the pill-shaped
  background control.

`tests/render/reftests.json` gains `a_rounded_box_has_a_rounded_ring`: the
ring's straight run painted, its square corner not, its diagonal band
painted, its far corner not, and the box's inside not.

## Checks

```
make test                596/596 suites (612/612 with main merged in)
make render-conformance  68/69 pages with the one recorded AVIF known failure
                         (69 of 69 accounted for); 41/41 body-origin pages
                         (69/70 of 70 after main's own reftest landed)
make check-docs          ok
```
