# Finding 745 — the Y increment stops at the Y deltas

## What was wrong

An AVIF still decoded to `nullptr` while the container, the refusals and the
grading harness around it were all verified — the picture decoder was the
one missing half. Building it surfaced the specification trap that decides
whether a decoder matches: in `palette_mode_info` (§6.8.2), the Y colour
deltas are decoded one larger than written (`palette_delta_y++`, used as
`+1`), while the U and V colour deltas of the very next statement are
decoded **without** that increment. Mirroring the Y rule onto chroma — the
natural reading, and what a libaom-derived decoder invites — shifts every
chroma palette colour by one per index and clips at 255, hiding the error
inside plausible output. A second, less exotic version of the same trap hid
in the oracle's own pipeline: chroma was subsampled twice on the way to
RGBA, destroying two quadrants of every picture while the luma-dominated
mean-error score stayed quiet.

## What changed

The oracle (`tools/conformance/av1_oracle.py`) and the C++ decoder
(`src/render/Av1IntraDecoder.cpp`) take the delta rule per plane verbatim
from §6.8.2 — Y increments at line 3765, U reads the raw symbol, V uses the
separate `delta_encode_palette_colors_v` path with wrap-around deltas and an
equi-probable sign bit — and the chroma crop in `yuv_to_rgba` is applied
exactly once. Both decoders agree on every fixture within the tolerances
that libheif itself meets (`make verify-avif`, 9/9), and the palette colour
paths are the ones the committed fixtures exercise (Y and UV palettes on
small blocks). When a decoder disagrees with libheif on chroma, check the
chroma pipeline first: crop/upsample and colour deltas, not the luma
prediction that dominates every aggregate score.

## Verification

`make verify-avif` 9/9 (6 committed fixtures with stored references
independently verified against libheif, 3 live-encoded), 8/8 refusal paths,
200 byte-flips crash-free; battery 760 suites including the
`745-avif-intra-frame-decode` corpus pin and the
`745-avif-decoder-refusals` pin; `make render-conformance` matches the AVIF
`<img>` page. The CDF goldens from Phase 565 are unchanged, which pins that
the new tables did not perturb the old ones.
