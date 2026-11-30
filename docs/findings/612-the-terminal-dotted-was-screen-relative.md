# Finding 612 — the terminal dotted was screen-relative

**Severity:** wrong rendering, confined to the terminal backend and to the
two styles that leave gaps (`dashed`, `dotted`). The bitmap backend was
unaffected.

**Found by:** reading `visit_outline` in `TerminalRenderer.cpp` while
closing row 48's "Still open" clause, which has said since Phase 512 that
`dotted` differs in detail between the backends (circles in the bitmap,
per-edge marks in the terminal).

**Repro:** a `dotted` border on a box that sits at an odd column. The
terminal left every other cell empty counting from the absolute column
(`c % 2`), so the first dot landed one cell in from the corner instead of
at the box's edge, and the whole pattern shifted by a cell whenever the
box scrolled. The bitmap starts its first dot at the box, so the pattern
is the box's. And the terminal drew the box-drawing quadruple dash (┈)
for `dotted`, which is a row of short dashes, so `dotted` looked like
`dashed` and neither looked like the bitmap's dots.

**What changed:** the gap now counts from the box's edge
(`(c - first_col) % 2`, `(r - first_row) % 2`), so the pattern is fixed to
the box at any column and rides with it on a scroll; and `dotted` is a
middle dot (·), which reads as dots and is distinct from `dashed`'s dash.

**What this does not fix:**

- The terminal still approximates the compound styles in glyphs. A border
  is one cell thick whatever the CSS width says, and `groove`, `ridge`,
  `inset` and `outset` are drawn with the `solid` glyphs (`-`, `|`, `+`)
  because a cell has no second tone to give. Row 48 keeps that clause.
- A dot in a cell is a character, not a circle: it cannot be the diameter
  the bitmap draws, nor spaced by the border width. The pattern now
  matches the bitmap's; the shape is the medium's.
