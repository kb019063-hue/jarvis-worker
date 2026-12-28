# The clip edge was a box ramp, and clear kept 127 of 255

**Finding 1374:** under `copy` beneath a single-rectangle clip, the engine
evaluated the clip and the shape as box coverage at the pixel centre —
the same geometric coverage `source-over` uses — where Chromium 158
samples the source at the pixel's four quarter points and ramps both
coverages as tent filters. And `clear` scaled the destination by a byte,
255 − shape_coverage, so a half-covered pixel kept 127/255 of its alpha
where the browser keeps a half.

The evidence separated cleanly because each probe held all but one thing
still. A solid at half alpha under a rect clip read, one pixel inside an
integer clip edge, 112 — 7/8 of 128, not the box coverage's full 128 —
and 16 one pixel outside a shape edge inside the clip: the tent ramp
0.5 + d − d|d|/2, reaching 1 a full pixel inside and 0 a full pixel
outside. Coincident shape and clip edges ramped once (112, not the
product's 98), distinct edges cutting one pixel kept both ramps in the
source scale with the destination share driven by the clip alone, and a
clip edge never spilled: outside it read zero a quarter pixel from the
edge, where a two-sided ramp would have given 4. At corners the coverage
sat a few counts above the tent product, by (1−tx)(1−ty) times the
squared larger box-coverage fraction.

The sampling was the other half. An opaque two-texel pattern under
`copy`+rect-clip read its neighbours' 3:1 mix (191, 64) *deep inside*
the clip, at 1×, 2× and 4× tile scales — quarter-point bilinear samples
averaged premultiplied, not a centre sample (pure texels, as
`source-over` answers and as this engine did). With smoothing off the
quarter points took the nearest texel each and the mix vanished, which
pinned the sample positions to the quarters rather than a wider filter.
Weighted by the clip tent at each point, the same average explains why
an upscaled `drawImage` at a clip edge reads redder than the plain
average: its inner samples count more. Two paints refused the whole
model and were measured apart: gradients centre-sample even here (a
hard stop at a pixel centre stays pure red/blue, a kink's peak stays
pure green, and a gradient at a clip edge reads full inside, zero
outside), and mask clips — diagonal path clips included — keep
geometric coverage and pure texels; a rect clip covering the whole
canvas likewise. The pattern sampler had hidden its half of this
behind a 1:1 shortcut that snapped every sample to the nearest texel,
correct only because pixel centres land on texel centres.

`clear`'s 127 was a byte where the browser keeps a fraction. At exactly
half coverage the keep byte is 255 − 128 = 127, scaling the destination
to 127/255 (alpha 127) where Chromium keeps 1/2 (alpha 128). Rect
coverage reaching the compositor is already quantised to sixteenths, so
the keep is reconstructed as the exact sixteenth and applied in float,
round-half-even at the scaling and the unpremultiply: a fourteen-point
sweep (keep 1/16…15/16, opaque and translucent destinations) then
matches everywhere but two red channels (207 and 201 there, 191 and 198
here — one premultiplied count's rounding at 12.5 and 62.5). One cell
does not fit either form: a diagonal path fill at half coverage reads
127 in Chromium (its rasteriser's coverage byte) where the same half
pixel by rect reads 128, and a single compositor cannot answer both
from one coverage byte; suite 1334's pin for that cell is unpinned by
this phase, with the reason recorded there.

Suite: `tests/suites/1374-canvas-copy-tent-sampling-and-clear-rounding.cpp`
(69 byte-exact cells of the 77-cell probe). Phase:
`docs/phases/1374-copy-under-a-rect-clip-is-sampled-at-quarter-points-and-clear-keeps-its-half.md`.
