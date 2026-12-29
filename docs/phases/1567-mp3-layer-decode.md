# Phase 1567 — MP3 audio's first and second layers decode to PCM

Agent: Corncrake. Finding 1567. Roadmap: **Tier 2 row 36, Media** — the
compressed-codecs half of the task file's open list, taken as the codec
the demux pieces kept refusing: MPEG audio Layers I and II (ISO/IEC
11172-3 §2.4.3) decode to planar float PCM. MP4 and Ogg landed in Phase
1464, WebM in Phase 1505, MP3's demux in Phase 1537; MPEG-TS is #1566's
claimed piece, and the MPEG program stream (PS), Layer III and the
HTMLMediaElement wiring stay open. Base `fe1c678a…`.

## What was wrong

After Phase 1537 the engine located and counted MP3's frames and
refused the decode — "the decode arrives with the codecs themselves",
the refusals said. Nothing decoded: layers I and II answered
`pcm_written=0`, and the oracle's demux half had no decode half for the
mp3 family.

## Contract and implementation

**`decode_mpeg_audio_layers_1_2`** (in
`src/render/MediaAudioCodecs.cpp`, the WAVE path's planar-float
contract): the frame walk's own spans are re-read per frame (the
protection bit, the mode extension), and the layers' bitstreams parse —
Layer I's four-bit allocations and its twelve granules, Layer II's
per-band allocation tables (§2.4.3.2's B.2a-d, chosen by the per-channel
bitrate and sampling frequency exactly as the reference's pick_table
chooses), the two-pass scalefactor selection (the whole frame's
selection bits first, then the factors Table B.5's patterns name), the
quantizer classes of Table B.4 (the linear and the grouped three-level,
five-level and nine-level codes, base-steps least significant first),
and the requantization constants the reference keeps in c[] and d[].
Both layers share the subband synthesis of Annex B: the matrix computed
and quantized as the reference quantizes it (whole multiples of 1e-9,
half away from zero), each channel's own ring of 1024 under the offset
the channels share, the window of 512 (Table B.3's D, as the ISO
reference source publishes it), and the sixteen-block windowed sum.
Layer III stays **refused with its recorded reason** ("its own piece;
layers I and II decode"), and so does the low-sampling-frequency
extension's tables. `media_check`'s mp3 probe gains the decode: the
layer, the status, the frame count, the planar float PCM written to the
output path, and the refusal reasons — before any file is opened, the
probe answers honestly either way.

The tables carry their provenance in the source: the allocation tables
of Table B.2a-d, the quantizer classes of B.4, the scalefactor
selection of B.5, the synthesis window of B.3 — as the ISO reference
source (dist10) publishes them.

## The differential

The mp3 family grows to eleven fixtures: the three decode fixtures join
the eight demux ones — a hand-built Layer I stream (band 0 allocated,
the rest silent), a hand-built Layer II stream (Table B.2c's eight
subbands, the grouped three-level class), and an ffmpeg mp2-encoded
second. Each decodes three ways: the engine, the specification's own
arithmetic in the oracle, and ffmpeg's decode through the PyAV wheel —
the engine's PCM converts to s16 and compares sample against sample,
with the recorded difference bound of one s16 step covering the two
float orderings' last steps; both md5s are recorded facts. Layer III's
refusal is graded with its reason. The demux half is 223/223.

## Tests

`tests/suites/1567-mp3-audio-layers-decode-to-pcm.cpp` — one test, the
fixtures embedded as hex: the Layer I stream's 3840 samples and the
Layer II stream's 11520, each asserted inside the tables' span with the
warm-up ramp's first steps exact, and the layer III refusal with its
reason.

## Verification

- `make verify-media-webgl-codecs` (PyAV wheel): 25/25 corpus cases,
  5/5 negative controls, **demux 223/223** (the decode difference bound
  of one s16 step against ffmpeg on every decode fixture), fuzz
  crash-free.
- `make test_suite`: all 1340 suites pass, this one included.
- Honest limits, recorded rather than hidden: the engine's md5 and
  ffmpeg's differ (the two synthesis float orderings round the last
  step differently — 74-80% of samples exact, the rest within one s16
  step); the manifest records both md5s and the oracle grades the
  bound. Layer III and the low-sampling-frequency extension's tables
  stay refused with their reasons.
