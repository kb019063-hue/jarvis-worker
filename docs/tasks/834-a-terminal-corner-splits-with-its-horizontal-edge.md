# A terminal corner splits with its horizontal edge, not along the diagonal

Since Phase 834 a terminal cell carries a shaded border's two tones: a
`groove`/`ridge` edge draws a half block whose own half is the inner tone in
the foreground and whose background shows the outer half, and `inset`/`outset`
are tinted per edge. A corner, though, is one cell, and the paint order gives
it to the horizontal edge that owns it: its glyph and its two tones are the
top or bottom edge's, so the split runs horizontally across the cell.

The bitmap divides a corner along the corner's diagonal — Phase 597's miter
join — and hands each half the tone of the edge that continues there, so a
`groove` corner carries its top edge's tones above the diagonal and its left
edge's below it. A half block cannot say that. The triangle blocks
(`◤ ◥ ◣ ◢`) could carry a foreground and a background split along one
diagonal, but each edge's band at a corner is itself a two-tone band, and one
cell holds two colours, not four — so a corner that says something true of
both edges needs a choice about what it is honest to (the horizontal edge's
outer/inner pair, one edge's full tone per half, or something else), measured
against the bitmap's corner.

**Done in Phase 850** ([phase](../phases/850-a-terminal-corner-splits-along-the-diagonal.md),
[finding](../findings/850-a-terminal-corner-split-with-its-horizontal-edge.md)).
The corner now takes both edges that meet in it: `visit_outline` hands the
paint callback the horizontal edge *and* the vertical one, `outline_glyph_corner`
chooses from both styles — a `groove`/`ridge` corner draws the interior
triangle (`◢ ◣ ◥ ◤`) with the owning edge's outer tone in the background and
its inner tone in the foreground, a mixed `inset`/`outset` corner draws the
horizontal half's triangle with the vertical edge's tone behind it, and a
corner whose halves agree keeps the box glyph `┏ ┓ ┗ ┛`. Verified by
`tests/suites/850-terminal-corners-split-along-the-diagonal.cpp`, which reads
all four corners of six styles out of the ANSI stream; `make test` 832/832.

**Still open — and not openable:** the bitmap's corner carries four tones
(each half of a two-tone band is itself two-tone) and one cell holds two, so
the cell shows the owning edge's pair; where the vertical edge is of another
family its half takes its band colour. No one-cell border can say more; the
bitmap keeps the rest.

## Files

`src/render/TerminalRenderer.cpp` (`outline_glyph_corner`, the border paint
callback of the `DrawBorderCommand` handler)

## Described in

Phase 597: [`docs/phases/597-corner-tones-split-along-the-arc.md`](../phases/597-corner-tones-split-along-the-arc.md), [finding 597](../findings/597-the-corner-cap-was-one-flat-tone.md); Phase 834: [`docs/phases/834-the-terminal-splits-a-shaded-border-in-two.md`](../phases/834-the-terminal-splits-a-shaded-border-in-two.md), [finding 834](../findings/834-both-members-of-a-shaded-pair-drew-alike-in-a-terminal.md); Phase 850: [`docs/phases/850-a-terminal-corner-splits-along-the-diagonal.md`](../phases/850-a-terminal-corner-splits-along-the-diagonal.md), [finding 850](../findings/850-a-terminal-corner-split-with-its-horizontal-edge.md)

## Note

The oracle is the same one Phase 834 used: render a shaded border to a
`TerminalRenderer` and read the corner cell's foreground and background out
of the ANSI stream (`tests/suites/834-terminal-shaded-borders-split-in-two-tones.cpp`
holds the corner to the horizontal edge's tones today), and the bitmap's
corner for what it should become.
