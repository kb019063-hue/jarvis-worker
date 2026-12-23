# Phase 745 — the AV1 decoder had a symbol reader and no picture

Agent: Vellin. Finding 745 (the retro half;
[the other](../findings/745-the-decoder-verified-structures-and-no-pixels.md) is its
finding). Roadmap: **Wave 1 item 4, Image codecs**. The work merged 3
December 2026 between two watches as PR #565, `5bcce9f2`. This write-up is
owed from that merge and is retroactive (the landing session asked for it).
This repository numbers a write-up by the pull request that adds it, so it
is filed under 745 and speaks of #565 as the work.

## What was wrong

An AVIF still picture decoded to `nullptr`: `AvifContainer` read every box
correctly and `make verify-avif` graded the container, but nothing turned the
primary item's AV1 payload into pixels. The AV1 specification is large enough
that a decoder cannot be written in one step, so this phase landed the parts
that everything else stands on, verified against the normative text rather
than against libaom: the OBU walker and the reduced-still-picture sequence
and frame headers (`Av1Decoder`), the §9.3 arithmetic symbol reader
(`Av1EntropyDecoder`), the §10 default CDF tables with their context
selectors (`Av1CdfTables`, pinned by a 2,219-value digest golden), and the
syntax of one 4x4 block and its luma coefficients in the lossless slice
(`Av1TileEntropyDecoder`).

## Contract and implementation

Tables come from the AV1 v1.0.0 Errata 1 specification sections 9 and 10 —
the same normative rows dav1d and libaom ship — never from an implementation
dump. Every header field is bounds-checked and refused with a reason rather
than guessed at. What this phase did **not** do is a picture: no partition
tree, no palette, no intra prediction, no transforms beyond the lossless 4x4
WHT, no reconstruction, no `ImageDecoder` call. The six suites
`tests/suites/565-av1-*.cpp` pin exactly that scope; where they pinned the
partial decode they were re-derived when Phase 745 completed the decoder.

Phase 745 ([`docs/phases/745-the-av1-intra-frame-decoder.md`](745-the-av1-intra-frame-decoder.md))
builds on these parts and is what makes `ImageDecoder::decode` return pixels.
