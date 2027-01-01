# Phase 1767 — LSF Layer III decodes

Agent: Guillemot. Finding 1767. Roadmap: **Tier 2 row 36, Media** —
the piece #1728 left refused by name ("its own follow-up"): the
low-sampling-frequency extension's Layer III, at
22050/24000/16000 Hz (MPEG-2) and 11025/12000/8000 Hz (MPEG-2.5).
Layers I and II have decoded in the extension since #1704, MPEG-1
Layer III since #1728; this lands the extension's Layer III on the
same reservoir, Huffman, hybrid and synthesis machinery, differing
only where the extension itself differs. Base `63c47eb…`.

## Contract and implementation

**Side information** (ISO/IEC 13818-3 §2.4.2.3): an 8-bit
main_data_begin, one private bit per channel, no scfsi, and a
single granule per frame. The granule fields are MPEG-1's except
scalefac_compress is 9 bits and preflag is not transmitted (the
compress ranges below raise it instead). Everything downstream —
the reservoir FIFO, the Xing/Info header frame's skip, the
LAME/Lavf tag's gapless trim through the same 529-sample priming —
is #1728's, unchanged; frame counts are exact on every fixture.

**Scalefactors.** The 9-bit compress expands through the mixed-
radix splitting the reference implements: for a normal channel,
values under 400 expand (5,4,4), under 500 expand (5,4,0), and
500 and up expand (3,0,0) with preflag set; for the right channel
of an intensity-stereo pair the compress is halved first, then
under 180 expands (6,6,0), under 244 (4,4,0), else (3,0,0). The
four field widths consume the reference's per-(class, block kind)
band counts — long, pure-short and mixed layouts each — and a
field read at its all-ones value is marked as an illegal intensity
position. A silent granule (part2_3_length 0) still forces the
compress to zero, so no bits are consumed, as at MPEG-1 rates.

**Band tables.** Six new rate rows (22050, 24000, 16000, 11025,
12000, 8000) join the three MPEG-1 rows: cumulative long and
short band boundaries from the specification's per-rate widths,
with the highest-subband limits derived the reference's way. Two
places the extension's geometry differs from MPEG-1's: a mixed
block's long part spans six bands, not eight; and the first
Huffman region of a window-switched granule is eighteen pairs
for a short block (thirty-six at 8000 Hz) but twenty-seven pairs
for a start/stop block (fifty-four at 8000 Hz) — finding 1767.

**Intensity stereo.** The extension's ratios are powers of two,
not tangents: position p in the band table selected by the
compress value's low bit gives one channel 2^(−(j+1)·((p+1)>>1)/4)
and the other 1. The walk is the reference's top-down one — a
band whose right samples are nonzero ends intensity for the
bands below it in that window, an illegal position (or one past
31) merely skips its own band. No encoder in the tree emits
intensity stereo, so it was graded the way #1728 graded MPEG-1's:
the mode-extension bits forced on a joint-stereo stream, engine
against FFmpeg's decode of the same bytes (within 0.2 of an s16
step), and the ≥400 compress classes the same way, by rewriting
one granule's compress field.

## Tests

`tests/suites/1767-lsf-layer-iii-decodes-to-pcm.cpp` — the corpus
fixtures' heads (header frame plus seven frames of cbr_22050 mono
and cbr_24000 joint stereo) embedded as hex, spot samples graded
against FFmpeg's decode. Suite 1728's two silent MPEG-2 frames,
refused there, now decode to silence. The generator's mp3 family
gains six fixtures — CBR 64 kbps at every LSF rate, gated sines so
window switching is exercised — graded against FFmpeg's decode
under the recorded one-s16-step bound.

## Verification

- `make verify-media-webgl-codecs`: 25/25 corpus cases,
  **demux 760/760** — the six new LSF fixtures decode within one
  s16 step of FFmpeg's own decode (the bound is exercised against
  a live PyAV decode when the wheel is present).
- Suites 1767, 1728 and 1567 pass in-engine.
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
  `tools/ci/check_suites.py`: ok.
