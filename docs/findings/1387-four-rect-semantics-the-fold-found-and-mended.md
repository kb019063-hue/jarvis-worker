# The rect semantics the fold found and mended

**Finding 1387.** The claim of row 16
([task](../tasks/1346-range-rectangles-return-empty-geometry.md)) raced
Phase [1372](1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md),
which landed its own `Range.getClientRects()`/`getBoundingClientRect()` first.
The fold kept the landed implementation, and the claim's wider page —
twenty-three answers against Chromium 158.0.8127.0, pinned as
`tests/suites/1387-range-client-rectangles.cpp` — found five behaviors where
the landed answer disagreed with the browser. This phase mends all five; after
the mends the page is identical to the browser at the hundredth of a pixel,
and Phase 1372's own thirteen-case oracle is byte-identical still. They have a
row of their own
([task](../tasks/1387-a-range-rect-edges-take-no-unit-snap.md)), struck by the
phase.

- **Rect edges are LayoutUnits.** The browser floors a rect's left edge to
  1/64 px and ceils its right edge, and a zero-width rect floors its x as a
  left edge does: the `cd` of `abcd`, a range from offset 1, is 19.28 wide
  (28.91 − 9.63) where the whole node's rect of the same two letters is 19.27
  — its edges already land on units — and the centered line's rect whose
  origin is a hundredth off a unit answers 90.36 + 19.28, not 90.37 + 19.27.
  A caret between glyphs floors: `abcd`'s caret at offset 1 is 9.625 (raw
  9.6328125) and at offset 3 is 28.890625 (raw 28.8984375), a hundredth below
  the rounded answer on both. Without the snap the engine answered the raw
  sums, short or long on every rect whose edges did not already land on the
  grid.
- **A `br` the range holds whole answers the caret just before it.** A range
  from after `ab` to before `cd` in `ab<br>cd` — its boundaries sitting on the
  br's own edges, its only content the br — answers `19.27,95 0x19`, the end
  of the line the br ends, as tall as the line. The landed code answered an
  empty list: the br has no layout box of its own, so the whole-element path
  skipped it, and the trailing-caret rule only fires when the end sits in
  text. The mend asks the caret column of the rendered text before the br; a
  br with none (a line the br opens) adds none here.
- **That caret is the last rendered text before the br in document order.**
  The br of `ab<b>cd</b><br>ef` ends the line the b's `cd` sits on — the
  caret is the end of `cd`, `38.53,290 0x19` — not the `ab` before the b,
  which is what a walk of direct text siblings answers (35.27). The landing
  session's trial caught the first walk exactly there; the mend walks the
  siblings' last rendered descendant.
- **A gap the line collapses away joins one node's slices on one line.** The
  second space of `ab  cd` belongs to no fragment — the collapse takes it —
  and the browser answers one rect of the whole 48.17 where a split at the
  gap answers 28.9 and 19.27. The landed merge required the next piece to
  start at the last one's offset, so the unmapped offset broke the run; the
  mend joins across the gap when every skipped offset is whitespace the style
  does not preserve. The composition with Phase 1372's own seam note holds:
  Chromium *splits* where two rendered fragments of one node meet (its
  documented deviation, untouched) and *merges* across a gap no glyph renders.
- **Only the outermost covered inline of a chain shows its box.** `<b><i>xy</i></b>`
  wholly covered is two rects — the b's box and the text's; the landed code
  emitted the i's box as well, three. The mend suppresses an element's box
  when a covered inline ancestor of its own will show one, blocks untouched
  (a whole-paragraph range still answers the paragraph's box beside its
  text's).

One measured disagreement stands where it is, and the suite pins none of it:
**an italic face's advance is a hundredth wide of the browser's** — the
engine's italic DejaVu mono advance is 9.6328125 where Chromium 158 answers
9.640625, so the caret after `ab<i>x</i><b>y</b>` lands at 38.53 where the
browser answers 38.55 — and the element's own `getBoundingClientRect`
disagrees by the same hundredth, which makes it the font metrics' and not the
rectangles'.
