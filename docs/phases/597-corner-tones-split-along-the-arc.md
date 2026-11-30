# Phase 597 — the corner cap splits its tones along the arc

**Finding:** [`docs/findings/597-the-corner-cap-was-one-flat-tone.md`](../findings/597-the-corner-cap-was-one-flat-tone.md)

Phase 567 shaped the band of a rounded box by its corner radius: a `RingMask`
trims every band pixel to the annulus between the outer curve and the inner
one, and four corner caps fill the pieces of that annulus the four straight
rectangles never reached. Each cap was filled in one flat tone — the
horizontal edge's — because that is what the straight bands had always done
at a square corner.

That is right for `solid`, and wrong for the four styles that shade an edge
or split its band. Phase 512 gave `groove`/`ridge` their two tones (outer
half and inner half) and `inset`/`outset` their per-edge tone, along the
straight runs. Along a corner arc the cap painted the base colour for
`groove`/`ridge` — neither tone at all — and the horizontal edge's tone
across the whole corner for `inset`/`outset`, so the top-right corner of an
inset border was dark all the way across where the right edge is light.
Finding 567 listed it under "What this does not fix"; row 49 of "Open tasks"
keeps it in its "Still open" clause.

## What was wrong

```cpp
// the cap, before
set_pixel(px, py, paint.full);   // one tone, the horizontal edge's
```

`paint.full` is the base colour for `groove`/`ridge` (their tones live in
`paint.outer`/`paint.inner`, which the cap never read) and the horizontal
edge's shaded tone for `inset`/`outset`.

## What changed

`src/render/BitmapRenderer.cpp`, in the `DrawBorderCommand` branch. The cap
now takes both edges that meet at its corner, the corner's arc centre, and
divides the residue between them:

- **The diagonal.** A pixel belongs to whichever of the two edges it is
  nearer — the corner square divided by its diagonal, the miter join. Each
  half takes the tone of the edge it continues, so the top-right corner of
  an inset border is dark on the top edge's side and light on the right
  edge's, instead of dark throughout.
- **Half the band's depth.** Within a half, a two-tone band divides at the
  radius halfway between the outer curve and the inner one the mask bounds
  the band by — the same place the straight band divides, measured from the
  corner's centre. A groove corner is dark outside that radius and light
  inside it on the top and left, and the reverse on the right.

Styles that do not shade or split (`solid`, `double`, `dashed`, `dotted`)
keep the horizontal edge's tone over the whole cap, exactly as before, and a
square box (`border-radius: 0`) builds no cap at all. The terminal backend
is unchanged: it draws glyphs, and a cell has no sub-cell curvature to give.

## The suite

`tests/suites/597-corner-tones-split-along-the-arc.cpp` renders a `6px`
border on a `20px` radius to a `BitmapRenderer` and reads pixels:

- `groove`: the straight runs divide outer-dark/inner-light on the top and
  outer-light on the right; the top-left cap divides at radius 17 (dark
  outside it, light inside); the top-right cap hands the corner to the
  right edge, whose inner half is dark; outside the outer curve and inside
  the inner one, nothing;
- `ridge`: the exact inverse, on the straight runs and both caps;
- `inset`: dark on the top and left, light on the right; the top-left
  corner dark throughout, the top-right divided by its diagonal;
- `outset`: the inverse shading, divided the same way;
- `solid`: one tone everywhere, the control that says the split only
  touches the four shading styles.

`tests/render/reftests.json` gains `a_shaded_border_splits_its_tones_along_the_arc`:
a groove box whose arc is dark outside the middle of the band and light
inside it, and an inset box whose top-right corner is dark on the top edge's
side of the diagonal and light on the right edge's.

## Checks

```
make test                627/627 suites (628/628 with main merged in)
make conformance         1973/1973 DOM trees
make js-conformance      1153/1158
make dom-conformance     678/678
make url-conformance     1188/1188
make xml-conformance     1718/1718
make diff-trees          1500/1500 equal to parse5
make wpt                 9570/9824 (no new failure)
make render-conformance  71/72 pages with the one recorded AVIF known failure
                         (72 of 72 accounted for); 41/41 body-origin pages;
                         45016/45016 canvas checks
make check-docs / check-numbers / check_rows   ok
```
