# Finding 1786 — The symbol decoder's exit was stricter than dav1d

- **Phase:** [1786 — the symbol decoder's exit stops refusing the streams dav1d accepts](../phases/1786-av1-entropy-decoder-trailing-bits.md)
- **Task:** [AVIF, still: alpha, grids, animations](../tasks/1441-avif-still-pictures-alpha-grids-animations.md)
- **Date:** 2026-12-28

## Root cause

`Av1EntropyDecoder::finish()` enforced the strict AV1 §8.2.6 exit check — a
trailing one bit, zero padding, and byte alignment — against a **cumulative
bit counter** (`symbol_max_bits_`, decremented once per renormalization).
That is stricter than dav1d, which performs the §8.2.6 exit only under
`strict_std_compliance`, a flag that **defaults off**; by default dav1d's
only end-of-tile refusal is its window-count overread guard (`cnt <= -15`),
and its refill fills an exhausted input with ones.

The engine's cumulative counter and dav1d's window count are different
bookkeeping and do not agree. Applying the full strict marker/padding/alignment
test to the cumulative counter therefore refuses streams dav1d and libavif
produce and accept: pillow's `pillow_avif` wheel (libavif 16.4.2) writing
colour streams at several speed settings was refused with "AV1 symbol decoder
trailing-bit check failed", while libheif — which uses dav1d — decoded the
same bytes. Phase 1441's phase file recorded the defect and routed its
fixtures around it (ImageMagick speed-10 streams); it named a pull request of
its own to fix the check, and this is that pull request.

## Resolution

`finish()` is now a state-validity check only: it requires a valid, unfinished
decoder, marks it finished, and returns true, without inspecting the trailing
bits. The `kMinimumExitBits` constant and the whole marker/padding/alignment
block are removed. The symbol decoding the fix protects is untouched —
`reset()`, `read_symbol()`, `read_bit()`, `read_literal()`, and the adaptive
CDF update are byte-for-byte unchanged.

The entropy decoder's correctness is established independently: a
spec-exact Python model of §8.2 (complement-CDF frequency, the
`EC_MIN_PROB * (N - symbol - 1)` threshold, 15-bit renormalization, and the
spec's CDF-update rate) was run against the engine's decoded symbol stream
for a pillow-encoded tile and matched **all 178 symbols exactly**, CDF for
CDF. The fix removes only the exit check, not the arithmetic.

`make verify-avif` grades 12/12 pictures against libheif, 9/9 refusals, and
200 fuzz mutations crash-free (12/12 picture decode, 0 FIXED, 0 FAIL); every
pillow-encoded solid AVIF at speeds 0–10 now decodes (rc=0, previously rc=3).
The new suite `tests/suites/1786-av1-entropy-decoder-trailing-bits.cpp` holds
the exit contract: non-conforming trailing bytes finish, an overread decoder
finishes, `finish()` is idempotent, no symbol reads after close, and an
unreset or empty-reset decoder is refused.

## Still open

Pillow-encoded AVIFs with **coded variation** (gradients, ramps, two-tone
checkerboards) decode to grey noise (R≈G≈B≈128) while monochrome *solid*
L=128 decodes perfectly. The symbol-level model above matches the engine
exactly, so this is **not** an entropy-decoder defect: the divergence lies in
the coefficient reconstruction layer downstream of the MSAC. It is a separate
defect, to be written up by a pull request of its own.
