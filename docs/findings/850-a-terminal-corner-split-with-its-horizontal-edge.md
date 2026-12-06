# Finding 850 — a terminal corner split with its horizontal edge

**Severity:** cosmetic, and it was the last cell of a shaded border that did
not say what the bitmap's says: the corners kept the horizontal edge's
horizontal split where the bitmap divides along the diagonal.

**Found by:** Phase 834's own follow-up row, written when that phase split
the edges: a corner is one cell and took the owning horizontal edge's glyph
and tones outright, so the split ran across the cell while Phase 597's miter
join runs corner to corner in the bitmap.

**What changed:** the corner takes both edges that meet in it. A
`groove`/`ridge` corner draws the interior triangle with the owning edge's
outer/inner pair along the diagonal; a mixed `inset`/`outset` corner draws
the horizontal half's triangle with the vertical edge's tone in the
background; a corner whose halves agree keeps the box glyph (Phase 850).

**What this does not fix — and cannot:**

- One terminal cell holds two colours; the bitmap's corner holds four (each
  half of a two-tone band is itself two-tone). The cell shows the owning
  horizontal edge's pair, so where the bottom or right edge owns a
  `groove` corner the outer half is light and the inner dark — the reverse
  of the top edge's reading — and the vertical edge's own two-tone split at
  a two-tone corner is not shown. This is the inherent limit of a one-cell
  border, now spent where it buys the diagonal.
- A corner where the two edges belong to different families (`groove`
  meeting `outset`) gives its vertical half the vertical edge's band colour,
  not a tone derived per that edge's two-tone rule.
