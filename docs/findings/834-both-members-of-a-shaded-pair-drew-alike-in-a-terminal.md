# Finding 834 — both members of a shaded pair drew alike in a terminal

**Severity:** cosmetic, but it left `groove` indistinguishable from `ridge`
and `inset` from `outset` in the terminal backend, which is the one thing
those styles are for.

**Found by:** Phase 646's own clause, the open remainder of the outline row:
that phase gave the four compound styles their own glyphs and recorded that a
cell holds one character, so the bitmap's two tones could not both show. The
claim was true of the *glyph* and not of the *cell*: a terminal cell carries a
foreground and a background colour, and Phase 646 used only the foreground.

**What changed:** `groove`/`ridge` draw a side-aware half block — `▄ ▀ ▐ ▌` —
whose own half is the inner tone in the foreground and whose background shows
the outer tone, with the tones derived as the bitmap derives them (halfway to
black and to white, dark side top/left, `ridge` the inverse of `groove`);
`inset`/`outset` keep their heavy lines, tinted dark on top/left for `inset`
and light there for `outset` (Phase 834).

**What this does not fix:**

- A corner is one cell and takes the horizontal edge that owns it, so its
  two tones split horizontally, where the bitmap splits a corner along the
  diagonal (Phase 597's miter join). Its own row carries this.
- A border is still one cell tall and wide whatever its width, and a wide
  two-tone band is drawn at the same scale — the same approximation Phase
  646 recorded, unchanged here.
