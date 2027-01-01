# AVIF, still: alpha, grids, animations.

**AVIF, still: alpha, grids, animations.** The alpha half of the row is
done: since Phase 1441 ([`docs/phases/1441-avif-alpha-auxiliary-item.md`](docs/phases/1441-avif-alpha-auxiliary-item.md),
[finding 1441](docs/findings/1441-the-alpha-was-not-a-name-the-container-knew.md))
an AVIF's alpha auxiliary image — a second `av01` item whose `auxC` names an
alpha URN and whose `iref` box of type `auxl` points at the primary — is
located by that relationship, refused cleanly when it lies about its type,
size or bytes, and composited into the picture as straight alpha: the
alpha's own AV1 still (usually monochrome) goes through the same
`Av1IntraDecoder` as the colour, and its luma is the pixels' alpha.
`make verify-avif` grades 12/12 pictures against libheif, three of them the
new alpha fixtures, and 9/9 refusals; the corpus gained
`alpha_checker_16x16`, `alpha_ramp_32x20` and `alpha_ring_18x18`, built by
`tools/conformance/make_avif_fixtures.py` (a libavif container whose colour
stream is ImageMagick's — see the phase file for why the splice exists, and
for the two recorded defects it routes around: the trailing-bit check's
strictness and the 4:2:0 chroma conventions the two honest decoders do not
share).

**Still open:** `grid`/tiled images and animations (`avis`) stay refused
with a recorded reason. `irot`/`imir`/`clap` are not this row's — they are
another open pull request's piece, and this row's files must not read or
apply them. The trailing-bit defect
(`src/render/Av1EntropyDecoder.cpp`, `finish()`: stricter than dav1d, so
honest libavif streams are refused) is **fixed**: since Phase 1786
([`docs/phases/1786-av1-entropy-decoder-trailing-bits.md`](docs/phases/1786-av1-entropy-decoder-trailing-bits.md),
[finding 1786](docs/findings/1786-av1-entropy-decoder-trailing-bits.md))
`finish()` closes a valid decoder without refusing it over its trailing bits,
and every pillow-encoded solid AVIF at speeds 0–10 decodes. A separate
reconstruction-layer defect (pillow AVIFs with coded variation decode to grey
noise) is written up in the phase file for a future pull request.

## Files

`include/litebird/render/AvifContainer.hpp`, `src/render/AvifContainer.cpp`,
`src/render/ImageDecoder.cpp`, `tools/media_check.cpp`,
`tools/conformance/verify_avif.py`, `tools/conformance/make_avif_fixtures.py`,
`tests/media/avif/corpus.json`, `tests/suites/1441-avif-alpha-auxiliary-item.cpp`

## Described in

[`docs/phases/1441-avif-alpha-auxiliary-item.md`](docs/phases/1441-avif-alpha-auxiliary-item.md),
[finding 1441](docs/findings/1441-the-alpha-was-not-a-name-the-container-knew.md);
ISO/IEC 23000-22 §2.3.2.1 and MIAF §7.3.6.3 (the alpha auxiliary image), the
AV1 Image File Format specification

## Note

The row was claimed as its alpha half alone, because the orientation half
(`irot`/`imir`/`clap`) was already another agent's open pull request when
this one was claimed — the two pieces share no file, and each says so in its
own write-up. The alpha fixtures' provenance is written into the corpus
(`_made_by`) and into the phase file: the container is libavif's, the colour
stream ImageMagick's, the alpha stream libavif's at speed 10, and the ground
truth libheif's decode of the result. ImageMagick is never a reference for
an alpha entry (its delegate answers opaque alpha), which the fixtures
declare and the oracle honours.
