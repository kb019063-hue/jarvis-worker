# Finding 903 — a rounded clip was a rectangle to the cells

**Severity:** cosmetic, and it made the two renderers disagree about one
display list: an `overflow: hidden` box with `border-radius` clipped to its
curve in the bitmap path (finding 156) and to its bounding rectangle in the
terminal path, so the terminal painted corner ink the pixels clip away.

**Found by:** the task row's own open clause — "cell-origin rather than pixel
clipping, rounded corners, and shadow blur" (Phase 183, finding 187) — which
had carried the rounded-corner half since the terminal's clip stack was a
`std::vector<Rect>`.

**What changed:** the clip stack carries the radius the command named, and
`inside_clip` asks whether any pixel of the cell would survive the rounded
box, the same rectangle-clamps-against-the-corner-circle test the pixels
answer one pixel at a time (Phase 903).

**What this does not fix:**

- A cell is still painted whole when only one of its pixels survives: that is
  the cell-origin approximation, and it is the same rule this finding chose,
  read from the other end. A terminal has no half cells.
- Shadow blur is the other clause on the row and is untouched: the terminal
  samples the bitmap painter's unblurred core alpha, not a kernel.
- The radius is mapped through the transform's axis ratio, as the bitmap path
  maps it, so a non-uniform or rotated transform gets an axis-aligned bound
  for the curve — the same approximation `clip_coverage` already records.
- A radius that fits inside one cell's corner (8px on a 10x20 grid) is
  invisible here and is not a defect: it is a limit of where a cell can show
  a curve at all.

**Recorded because the first answer was wrong:** asking the cell's centre
(which is what the old top-left-point test generalized to) lost corner cells
the pixels would have painted — a 70x90 box with a 40px radius drew as a
rectangle, and the verifier's `rounded_clip_corners` grid went red on the
fixed renderer, not only on the baseline. The measurement that settled it is
in the phase write-up: the fixture's boxes are 200px wide because at 10x20
cells a 20px corner cannot be seen, and the suite's own control
(`rounded_clip_straight_edges`) says the curve is the difference and not the
clipping.
