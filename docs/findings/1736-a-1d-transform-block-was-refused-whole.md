# Finding 1736 — a still with a 1D transform block was refused whole, and the road to it had five more defects

**Status: fixed** (Phase 1736).

**Severity:** a still picture that used the reduced transform set's
1D types came back with no pixels at all. The trigger is not exotic:
libavif chooses `H_DCT`/`V_DCT` blocks for plain gradients, so a
32x20 white-to-black ramp written by ImageMagick was refused
outright (`media_check --decode-avif` exit 3, "malformed AV1 tile
data" from `decode_coeffs`).

**Cause.** The named cause was the missing 1D coefficient scan:
there is no default-scan table for the 1D classes (spec §5.11.38) —
a vertical transform's coefficients are read across each row in
turn, a horizontal one's down each column — and the decoder treated
the classes as out of scope. But holding the bit position against
dav1d 1.4.1 showed the fork was earlier and wider:

1. `Av1EntropyDecoder::read_symbol` did not implement the spec's
   `update_cdf`: the rate now is `4 + (count >> 4) + (n_symbols > 2)`
   (the caller passes the last index, so `symbol_count > 3`), entries
   below the decoded symbol move toward 0 and entries at or above it
   toward the top. With the old rate the decoder desynchronised
   inside the first coefficients of an ordinary 2D picture.
2. There was no superblock loop and the partition gating used the
   wrong units (`have_h`/`have_v` are 4px-unit questions, with silent
   descent where neither fires). The 96x64 picture was refused for
   this alone.
3. Context offsets were transposed: `SigRefOff` pairs are `(dx, dy)`,
   the 1D base-context index is row for VERT and column for HORIZ,
   and `MagRefOff`'s VERT/HORIZ rows (and zero conditions) were
   swapped. `row_tx_type` likewise swapped `V_DCT`/`H_DCT`.
4. Rectangular transforms applied the 2896 pre-scale in both passes;
   it belongs once, before the first. The dedicated single-pass 1D
   reconstructions are gone: both passes always run, and the identity
   pass still rounds and clamps.
5. `SPLIT_TX_SIZE` was not the `sub` chain, a skipped block still
   read a tx size, and the skip context was invented rather than
   dav1d's table. `InterTx` filled a quarter of the block it meant
   to fill.

Once the bits agreed, the pixels still did not, in the prediction
half of the decoder:

6. `V_PRED`/`H_PRED` were plain copies; the directional process
   filters and upsamples the edges first, and the copies skipped
   both.
7. The reference extensions above-right and below-left read samples
   that had not been decoded — the value left in the reconstruction
   array by initialisation, or by an earlier picture. The spec
   (§7.11.2.1) takes `haveAboveRight`/`haveBelowLeft` as inputs and
   never assigns them; dav1d's partition-tree flag propagation
   (`intra_edge.c`) is the de-facto assignment, and the decoder now
   propagates the same flags from the superblock root to each
   transform block.
8. The intra filter type is a coding-block property (spec §7.11.2.8
   reads `MiRow`/`MiCol`); taken at the transform block it picked
   the smooth strength for blocks whose coding block's neighbours
   were not smooth.
9. CFL's luma clamp is the coding block's extent
   (`MaxLumaW = startX + stepX*4`), not the frame's, and its scaled
   difference rounds with sign-magnitude `Round2Signed`, not the
   floor form.

**Evidence.** Suite `tests/suites/1736-avif-1d-transform-decode.cpp`
embeds the 32x20 gradient and the 96x64 picture and asserts their
decodes against libheif within the loop-filter tolerance (measured
max diff 1 and 9). Beyond the suite, thirteen stills — nine probes
and five quality-90 sweep encodings chosen because libavif emits 1D
blocks there — match dav1d `--inloopfilters none` element for
element on every plane (0 differing samples), and
`make verify-avif` is 12/12 with refusals and fuzz unchanged. The
Phase 745 suites pass unchanged.

**Still open:** the loop filters (deblock, CDEF, restoration) are
not applied by this decoder; `grid`, `avis`, `irot`/`imir`/`clap`
stay refused.
