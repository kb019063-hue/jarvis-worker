# Finding 597 — the corner cap was one flat tone

**Severity:** wrong rendering, confined to the four styles that shade or
split a band, on a rounded box. `solid` was unaffected.

**Found by:** reading the corner cap Phase 567 added. It filled the piece of
the annulus the straight rectangles never reached with `paint.full` — the
horizontal edge's tone. For `groove` and `ridge` that is the base colour,
because their two tones live in `paint.outer` and `paint.inner`, which the
cap never read; for `inset` and `outset` it is the horizontal edge's shaded
tone, painted across the whole corner.

**Repro:**

```html
<style>
  body { margin: 0 }
  .g { width: 40px; height: 40px; border-radius: 20px;
       border: 6px groove #f00 }
  .i { width: 40px; height: 40px; border-radius: 20px;
       border: 6px inset #f00 }
</style>
<div class="g"></div>
<div class="i"></div>
```

The groove box's corners were flat red: the straight runs split dark-outer /
light-inner, the arcs did not. The inset box's top-right corner was dark
all the way across, where the right edge is light — the corner belonged to
the top edge alone.

**What changed:** the cap takes both edges that meet at its corner and the
corner's arc centre. It divides the corner by its diagonal between those
edges (the miter join), so each half takes the tone of the edge it
continues, and within a half it divides a two-tone band at the radius
halfway between the outer curve and the inner one — where the straight band
divides it too. `solid`, `double`, `dashed` and `dotted` keep the horizontal
edge's tone over the whole cap, and a square box builds no cap.

**What this does not fix:**

- The terminal backend still approximates the compound styles in glyphs, and
  `dotted` differs in detail between the two backends. A character cell has
  no sub-cell curvature to give, so a rounded band is still drawn as a square
  frame in text output (row 49 keeps that clause).
- `dashed`, `dotted` and `double` do not continue their pattern along the
  arc: the cap paints them in the edge's flat tone, so a dashed corner is
  solid for the length of the curve. Continuing a dash pattern around a
  corner is a separate piece of work.
- One `border-radius` per corner: the four-value syntax is not parsed, so all
  four corners are rounded by the same amount. That was already true of the
  background.
