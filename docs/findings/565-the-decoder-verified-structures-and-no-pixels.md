# Finding 565 — the decoder verified structures and no pixels

## What was wrong

Phase 565 landed the verified halves of an AV1 decoder — headers, the
arithmetic coder, the default CDF tables, one 4x4 block's syntax — and the
picture those parts exist for still did not exist. `ImageDecoder::decode`
returned `nullptr` for every AVIF while `make verify-avif` reported
"AV1 picture decode: 0/9 pass, 9 known unimplemented". The CDF tables
covered only the slice the 4x4 work needed (q-context 0, TX_4X4, luma), so
even a completed frame loop would have had nothing to read larger transforms,
chroma or the palette symbol sets from. The suite goldens pinned the partial
decode; they are only meaningful next to the scope statement in the phase
write-up.

## What changed

Phase 745 ([`docs/phases/745-the-av1-intra-frame-decoder.md`](../phases/745-the-av1-intra-frame-decoder.md),
[finding 745](745-the-y-increment-stops-at-the-y-deltas.md)) completes the
decoder from the same normative tables: the full partition tree, palette mode
info and its color-index map, every intra mode with the edge filter and
upsample, general transform sizes and types, dequantization and inverse
DCT/ADST/WHT/identity, and the `ImageDecoder::decode` call. The remaining
CDF tables live in generated `Av1SpecTables.{hpp,cpp}`, regenerated from the
spec by `tools/conformance/gen_cpp_tables.py`, so table coverage is no longer
a hand-kept slice. The old suites still pass unchanged where their scope did
not move.

## Verification

`make verify-avif` now reports 9/9 pictures PASS against libheif (six
committed fixtures plus three live-encoded), with the container, refusal and
fuzz halves unchanged: 9/9 containers exact, 8/8 refusals, 200 mutations
crash-free. The `tests/render/reftests.json` AVIF `<img>` page that this
finding's state kept as `known_failure` is measured and matches.
