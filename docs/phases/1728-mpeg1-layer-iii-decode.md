# Phase 1728 — MPEG-1 Layer III decodes

Agent: Guillemot. Finding 1728. Roadmap: **Tier 2 row 36, Media** —
Layer III, recorded as its own piece by #1567 and again by #1704
("Layer III stays refused — its own piece, in both extensions").
This piece lands the MPEG-1 half of it: the Huffman-coded granules,
the bit reservoir, the MDCT hybrid and the shared subband synthesis
Layer I/II already use. The low-sampling-frequency extension's
Layer III (one granule per frame, its own scalefactor scheme) stays
refused with its recorded reason. Base `02d7671a…`.

## Contract and implementation

**Side information** (ISO/IEC 11172-3 §2.4.2.3): main_data_begin,
private bits, per-channel scfsi, then per granule and channel
part2_3_length, big_values (clamped to 288), global_gain,
scalefac_compress, window_switching with the long bands' region
bounds and preflag or the short bands' block type, mixed flag,
table selects and subblock gains. Scalefactors read with the
specification's slen table, or reused in the scfsi groups
(6/5/5/5 long bands) from the previous granule.

**The reservoir.** Each frame appends its main-data segment (the
bytes after its side information) to a FIFO; a granule starts
`main_data_begin` bytes back from its frame's segment start. The
stream's first frame, when it carries a Xing/Info header, is
skipped as audio entirely but still feeds the reservoir — its
granules are silent filler the encoder counted on. A stream that
mixes layers is refused: Layer III after Layers I/II or the other
way round is malformed, not a decode.

**Huffman and dequantization.** The 34 codebooks (tables 0–31 and
the count-1 tables 32/33) as bit-walks, checked entry for entry
against the reference decoder's tables before they were used.
Big-values pairs dequantize through the region table selects with
the linbits extension for magnitudes at the codebooks' edges;
count-1 quads follow with the reference's rewind rule (a quad that
runs past the granule's length is dropped whole). Gains are
`2^(-(scalefactor·2^(scalefac_scale+1) − global_gain + 210)/4)`,
with the mid/side −2 adjustment (finding 1728).

**Joint stereo.** Mid/side unmixing over the touched spectrum
(finding 1728), intensity stereo above the right channel's last
nonzero band with the tan tables — the √2 folds pair with the
gain adjustment so the three mode extensions (MS only, intensity
only, both) all read the same dequantized values, and each was
graded against FFmpeg's decode of the same bytes with the
mode-extension bits forced, since no encoder in the tree emits
intensity stereo.

**Hybrid and synthesis.** Alias reduction over every subband pair
for long blocks (finding 1728), the IMDCT with the specification's
start/stop/short windows, overlap-add into a per-subband
accumulator keyed to absolute granule time, frequency inversion,
and the shared 512-tap synthesis filterbank Layers I/II use.

**Gapless trimming.** Behind a Xing/Info header, a LAME/Lavf tag
(Lavf is FFmpeg's muxer's tag; the magic is required — an untagged
header trims nothing) records the encoder delay and padding. The
front trim is `delay + 529`, the back trim `max(padding − 529, 0)`:
529 is this synthesis's priming measured against FFmpeg's, so the
stored counts (which exclude the decoder delay, as the tag
specifies) land on the same samples FFmpeg emits. Frame counts
are exact on every fixture: CBR and VBR give 44928 samples per
channel, the hand-built silent stream 10368.

## Tests

`tests/suites/1728-mpeg1-layer-iii-decodes-to-pcm.cpp` — the corpus
fixtures' heads (header frame plus two frames of each of
cbr_44100 and vbr_44100) embedded as hex, spot samples graded
against FFmpeg's decode, and two silent MPEG-2 Layer III frames
refused with the extension's reason. Suite 1567's silent Layer III
frames now decode to silence instead of refusing.

## Verification

- `make verify-media-webgl-codecs`: 25/25 corpus cases,
  **demux 548/548** in a wheel-less run — the three MPEG-1 Layer III
  fixtures (CBR mono, VBR joint-stereo, hand-built silent) decode
  within one s16 step of FFmpeg's own decode (measured max float
  difference 8.4e-7 on the CBR/VBR files against a live PyAV
  decode).
- Suites 1728 and 1567 pass in-engine (the full local run aborts
  later on suite 906's 200 ms timing bound in this sandbox —
  207 ms measured — unrelated to this change; CI decides).
- `tools/ci/check_docs.py --base origin/main`: 0 failures.
  `tools/ci/check_suites.py`: ok.
