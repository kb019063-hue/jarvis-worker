# Phase 745 — the AV1 intra-frame decoder

Agent: Vellin. Finding 745. Roadmap: **Wave 1 item 4, Image codecs** —
"AVIF still: an AV1 intra-frame decoder". Base `f29b3d4e6c922bfe918eda439bb88840fff1a8a`.

## What was wrong

An AVIF still decoded to `nullptr` while every part around it was verified:
`AvifContainer` parsed the container byte-exact, `make verify-avif` graded
it (9/9) and refused every tampering (8/8), and an oracle graded a reference
decode against libheif — but `Av1Decoder` stopped at the frame header and
`ImageDecoder::decode` had nothing to call. The corpus's own entry said
`picture_status: "unimplemented"` and the one AVIF reftest in
`tests/render/reftests.json` sat behind a `known_failure` "until an AV1
picture decoder lands".

## Contract and implementation

Scope is the still picture an AVIF primary item holds: one intra frame,
reduced-still-picture headers, one tile. **Alpha (`auxl`), `grid`/tiled
items, animations (`avis`) and `irot`/`imir`/`clap` are out of scope and
stay refused.** Intra blocks only — `intrabc`, segmentation, loop
restoration and film grain are refused; palette coding and filter intra are
in. The work landed in two verified halves:

1. **Oracle first** (`tools/conformance/av1_oracle.py`): a readable
   specification-defined decoder, expanded symbol-by-symbol from the AV1
   v1.0.0 Errata 1 pseudocode, verified against libheif's decode of the same
   files and cross-checked against dav1d's exact integer path — not tuned
   against either output. Six committed fixtures decode to their agreed
   pixel arrays within per-pair tolerance; three further pictures are
   encoded live by the harness's libheif and graded the same way.
2. **C++ port** (`src/render/Av1IntraDecoder.cpp`, 1:1 with the oracle):
   the syntax of frame header, tile group, SB and 4x4-block partition tree,
   the normative §10 tables in generated `Av1SpecTables.{hpp,cpp}`
   (`tools/conformance/gen_cpp_tables.py`), palette mode info and its
   color-index map, all thirteen intra modes with the §7.11 edge filter and
   2x upsample, transform size/type decoding and the inverse DCT/ADST/WHT/
   identity of §7.13, dequantization, prediction + coefficients, and the
   BT.601 studio-swing YUV-to-RGBA of `ImageDecoder`. `ImageDecoder::decode`
   parses the container and calls it.

Goldens are derived from the specification text and the independently
libheif-verified oracle (`tools/conformance/goldens/`), never from a
reference decoder's output dumped to disk.

## Verification

`make verify-avif`: **9/9 pictures PASS** against libheif (6 committed
+ 3 live), 9/9 container checks, 8/8 refusals, 200 byte-flips crash-free.
The battery: 760 suites green, including `745-avif-intra-frame-decode` (the
whole corpus decoded by `ImageDecoder::decode` against its reference RGBA
tolerances) and `745-avif-decoder-refusals`. `make render-conformance`: the
AVIF `<img>` page measures and matches. The AVIF `known_failure` reftest
row is flipped. Write-ups: [finding 745](../findings/745-the-y-increment-stops-at-the-y-deltas.md).
