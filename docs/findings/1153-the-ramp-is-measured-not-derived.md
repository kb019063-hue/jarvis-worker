# 1153. The ramp is measured, not derived — and the fault was never where it looked

[Phase 1153](../phases/1153-an-inline-boxs-background-is-its-content-area-and-its-gradient-paints.md)
painted an inline box's background where the browser paints it, and its
gradient at all. Three things in the work are worth more than the fix.

**The gradient's geometry is not in the standard's prose, and a spec-first
implementation loses rows.** CSS Backgrounds 3 resolves a gradient against
"the background positioning area" of the box being painted; for an inline box
that fragments across lines, the natural reading — each fragment paints the
ramp over its own area — is wrong in the browser. Chromium 158 puts the
red|blue edge of a 50% hard stop on `ab cd ef / gh ij` (77px and 48px lines)
at x62.5: half of the *stacked* strip, six pixels inside the first line, with
the second line blue from edge to edge. No per-line reading reaches that
number; only a probe does. The model that fits — the box's lines stood one
after another as one strip, each line sampling the whole strip's ramp through
a clip of its own band — is the same model the generated-box pictures of
Phase 1106 already carried, which is the only reason it was findable in one
trial. Where the standard names a painting area, the browser's answer for a
fragmented box is a geometry question, and the geometry comes from pixels.

**"The painter paints nothing" was a fault in layout.** The gradient's
absence looked like a painter gap: the fragment walk had no gradient branch.
The first debug print at paint time turned the question over — the style the
fragments carried had `background_layers.size() == 0` for a span that
declared one by shorthand, longhand and class rule alike. The declaration was
parsed fine; the painter's inputs were starved two files away, in
`collect_items`'s merge, which folded four background fields down to inline
descendants and silently dropped every image layer. Before blaming a painter
for painting nothing, print what its style actually holds: the mend was one
merge, and the painter half of the fix would have been dead weight without
it.

**Emulate the coordinate system, clip the paint.** The strip's first cut
moved the painted rectangle back by the carry — the ramp landed correct and
the pixels landed in the neighbouring cell, red across a green span. The
browser carries the ramp's *origin*, not the paint's rectangle: the emulated
strip and the visible band are two rectangles, and a clip is what makes one
command serve both (`PushClipCommand` to the band, the ramp resolved against
the strip). Any background whose position is measured along a box — a ramp, a
picture, a repeating tile — on a box that wraps will want the same split, and
the engine already has the clip to carry it.

**The repeating-gradient rasterizer paints nothing anywhere** — a plain
block, on `main` as on this head — which bounds every claim this phase makes
about gradients and stands outside the task it was found in. It is written
down here so the next gradient work knows a `0 gradient pixels` reading may
be that fault, not its own.

**The hard edge is the later stop's, and a tolerance hides a boundary.**
The strip model was verified by a flat-cell pixel trial that answered zero —
and the watch's column-exact read found one column on each line red where
the browser paints blue. Two faults hid inside that zero. The strip's width
was the float sum of the lines' widths (125.125) where the browser snaps
each line to whole pixels (125) — which put the 50% stop at 62.5625, past
pixel 62's sample — and the stop rule answered the *earlier* stop when a
sample landed exactly on it, where the browser hands that pixel to the
later stop. Both are the same lesson as the strip itself: the geometry is
the browser's, not the sum, and the tie-break at the edge is the browser's
too. The trial missed the first because a flat-cell scan excludes any pixel
whose neighbourhood straddles the edge — the boundary column is exactly
that — and the suite missed it because its stop asserts carry a pixel of
tolerance. When the answer is an edge, measure the edge: a column that
changes colour across a hard stop needs a read of that column, not a scan
that skips it.
