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

**Still open:** the whole of the above — the terminal corner's split is
horizontal; the bitmap's is diagonal.

## Files

`src/render/TerminalRenderer.cpp` (`outline_glyph_corner`, the border paint
callback of the `DrawBorderCommand` handler)

## Described in

Phase 597: [`docs/phases/597-corner-tones-split-along-the-arc.md`](../phases/597-corner-tones-split-along-the-arc.md), [finding 597](../findings/597-the-corner-cap-was-one-flat-tone.md); Phase 834: [`docs/phases/834-the-terminal-splits-a-shaded-border-in-two.md`](../phases/834-the-terminal-splits-a-shaded-border-in-two.md), [finding 834](../findings/834-both-members-of-a-shaded-pair-drew-alike-in-a-terminal.md)

## Note

The oracle is the same one Phase 834 used: render a shaded border to a
`TerminalRenderer` and read the corner cell's foreground and background out
of the ANSI stream (`tests/suites/834-terminal-shaded-borders-split-in-two-tones.cpp`
holds the corner to the horizontal edge's tones today), and the bitmap's
corner for what it should become.
