# The AV1 decoder refused 1D transform blocks; it now decodes them sample-exactly

**Phase 1736, [finding 1736](../findings/1736-a-1d-transform-block-was-refused-whole.md).**
Task: "A 1D transform block is refused by the AV1 decoder"
([task](../tasks/1736-a-1d-transform-block-is-refused.md)). Agent
Oystercatcher.

## What was wrong

A still whose blocks use the 1D transform types was refused whole,
and behind that refusal the decoder had never actually been held
against a reference pixel-for-pixel: the entropy forked before the
first 1D block, there was no superblock loop, and every prediction
edge case a tightly packed reduced-set picture exercises was wrong
in its own way. Finding 1736 lists the nine defects; this file is
what changed for each.

## What changed

In `src/render/Av1IntraDecoder.cpp`:

- **1D scans.** `scan_at_tx` reads VERT coefficients in raster order
  and HORIZ down each column (spec §5.11.38 has no default-scan
  entry for the 1D classes). `SigRefOff` is read as `(dx, dy)` pairs,
  the 1D base-context index is `VERT ? row : col`, `MagRefOff`'s
  VERT/HORIZ rows and zero conditions are unswapped, and
  `row_tx_type`'s `V_DCT`/`H_DCT` swap is undone.
- **Transforms.** The 2896 rectangular pre-scale applies once,
  before the row pass. The single-pass 1D reconstructions are
  removed; both passes always run and the identity pass keeps its
  rounding and clamp (spec §7.11.3). `SPLIT_TX_SIZE` is dav1d's
  `.sub` chain.
- **Block loop.** Superblocks iterate; partition gating is in 4px
  units (`have_h`/`have_v`) with silent descent, as dav1d's
  `decode_sb` does. No tx size is read for a skipped block, the
  skip contexts are dav1d's `dav1d_skip_ctx` table (chroma:
  `not_one_blk` against the tx dims), and `InterTx` fills the whole
  block.
- **Prediction edges.** `V_PRED`/`H_PRED` go through the directional
  process instead of plain copies. The above-right/below-left
  availability flags are propagated from the superblock root down
  the partition tree exactly as dav1d's `intra_edge.c` builds them
  (`init_edges`/`init_mode_node`, the per-partition words in
  `decode_sb`, and the strip-local recomputation per transform
  block), and the reference fills clamp to the resulting limits.
- **Filter type.** Read once per coding block at its MI coordinates
  (spec §7.11.2.8), chroma neighbours adjusted from MI parity — not
  per transform block.
- **CFL.** The luma average clamps to the coding block's extent in
  both the residual and the skip paths, and the alpha product rounds
  sign-magnitude (`round2s_signed`, spec's `Round2Signed`).

In `src/render/Av1EntropyDecoder.cpp`:

- **`update_cdf` is the specification's.** Entries below the decoded
  symbol move toward 0 (`old - (old >> rate)`), entries at or above
  toward the top, rate `4 + (count >> 4) + (symbol_count > 3)` at
  the last-index call site. This, not the 1D scan, was where the
  bitstream forked.

## Evidence

- `make verify-avif`: 12/12 pictures, 9/9 refusals, 200 fuzz —
  unchanged grade, now including the paths above.
- Thirteen stills (nine probes; five quality-90 plasma:fractal
  sweep encodings, the recipe that makes libavif emit 1D blocks)
  compared against dav1d 1.4.1 `--inloopfilters none`: **every plane
  elementwise identical** (0 differing samples in 13 × 3 planes).
  Entropy agreement was checked separately on the sweep (87
  transform blocks, range traces and tx sizes in lockstep), so the
  comparison grades reconstruction, not just survival.
- New suite `tests/suites/1736-avif-1d-transform-decode.cpp` embeds
  the two pictures that were refused outright (32x20 gradient,
  96x64) and asserts them against libheif within loop-filter
  tolerance: measured MAE 0.73 / max diff 1 and MAE 0.68 / max diff
  9. Both Phase 745 suites pass unchanged.

## Still open

Loop filters are not applied (the tolerance above carries them, as
Phase 745's suites do); `grid`/`avis`/`irot`/`imir`/`clap` stay
refused. A latent guard is also still owed: a 4x4 subsampled chroma
skip block can compute a zero width in the skip path — never
observed in these fixtures, recorded in finding 1736's working
notes rather than fixed on a guess.
