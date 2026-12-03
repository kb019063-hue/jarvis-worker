# Finding 646 — the terminal drew shaded borders as solid

**Severity:** cosmetic, but it made four of the seven non-solid border
styles indistinguishable from `solid` in the terminal backend.

**Found by:** Phase 512's own clause, the open remainder of row 47: the
terminal backend drew `groove`, `ridge`, `inset` and `outset` with the
`solid` glyphs `-`, `|` and `+`, so a shaded border looked flat.

**What changed:** `groove`/`ridge` are `░`, and `inset`/`outset` are the
heavy `━`, `┃` and `┏ ┓ ┗ ┛` (Phase 646).

**What this does not fix:**

- `groove` and `ridge` are the same glyph, and `inset` and `outset` are the
  same glyph. A cell holds one character, so the two tones the bitmap draws
  cannot both show in the terminal. This is the inherent limit of a one-cell
  border, and row 47 keeps it as its clause.
- A border is still one cell wide. A two-cell tone split would need a
  different layout, and is not attempted here.
