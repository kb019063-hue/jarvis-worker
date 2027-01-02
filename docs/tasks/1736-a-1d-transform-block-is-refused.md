# A 1D transform block is refused by the AV1 decoder

**Status: fixed in Phase 1736.** An AVIF still whose blocks use the 1D
transform types (`H_DCT`/`V_DCT` and kin from the reduced tx set) was
refused whole: `decode_coeffs` answered "malformed AV1 tile data"
because the 1D tx-class scans were out of scope, although
`get_coeff_base_ctx`/`get_br_ctx` already carried the VERT/HORIZ
context branches and `reconstruct` already mapped the 1D types. Plain
pictures trigger it — a 32x20 white-to-black gradient and a 96x64
picture written by libavif both used 1D blocks and both came back
refused. The refusal was the visible tip of a longer chain, each link
found by holding one block against a reference decode until the
decoder's own bit position agreed with the reference's again:

- the CDF adaptation rate in `Av1EntropyDecoder::read_symbol` was not
  the specification's `update_cdf`, so the arithmetic decoder forked
  from the bitstream before the first 1D block was ever reached;
- there was no superblock loop, and the partition questions were
  gated in the wrong units;
- the rectangular transforms applied the 2896 pre-scale twice;
- `V_PRED`/`H_PRED` were plain copies that skipped the edge filtering
  the directional process applies;
- the prediction reference extensions read samples past the block
  edges that had not been decoded yet (a 1D block's neighbours are
  exactly the tightly packed ones a reduced-set encoder emits);
- the CFL luma average clamped to the frame instead of the coding
  block, and its product rounded floor-wise instead of
  sign-magnitude;
- the intra filter type was read at the transform block instead of
  the coding block.

Phase 1736 fixes each of these and measures the result: thirteen
stills (the nine probes above plus five quality-90 plasma:fractal
sweep encodings, the recipe that makes libavif emit 1D blocks) now
match a reference decode with loop filters off sample for sample on
every plane, and `make verify-avif` stays 12/12. The committed suite
`tests/suites/1736-avif-1d-transform-decode.cpp` pins two of the
pictures that were refused (the 32x20 gradient and the 96x64
picture) against libheif's own pixels.

Still open, and not this task: `grid` images, animations, and
`irot`/`imir`/`clap` stay refused, as do the loop filters the decoder
does not apply (the suite's tolerance carries that difference, as
Phase 745's does).

## Files

`src/render/Av1IntraDecoder.cpp`, `src/render/Av1EntropyDecoder.cpp`,
`tests/suites/1736-avif-1d-transform-decode.cpp`

## Described in

[finding 1736](../findings/1736-a-1d-transform-block-was-refused-whole.md),
[phase 1736](../phases/1736-the-av1-decoder-refused-1d-transform-blocks.md)

## Note

Measured 28 December 2026. Before the phase, `media_check
--decode-avif` exited 3 (refused) on the 32x20 gradient (`vgrad`), a
second 32x20 gradient variant and the 96x64 picture, and exited 0
with wrong pixels (max channel diff 1–33 against libheif) on the six
other probes. After it, all thirteen stills decode and are
elementwise identical to dav1d 1.4.1 with `--inloopfilters none` on
all three planes; against libheif with filtering the suite's two
fixtures measure max diff 1 (32x20) and 9 (96x64), MAE 0.73 and
0.68 — the loop filters' contribution.
