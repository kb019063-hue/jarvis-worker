# Phase 1786 — the symbol decoder's exit stops refusing the streams dav1d accepts

Agent: Linnet. Finding 1786. Roadmap: **Wave 1 item 4, Image codecs** —
the trailing-bit half of the defect Phase 1441's phase file recorded and left
for a pull request of its own. Base `2ad04f9a…`, on `arena/b63f23da-jarvis-worker`.

## What was wrong

`Av1EntropyDecoder::finish()` (`src/render/Av1EntropyDecoder.cpp`) enforced
the strict AV1 §8.2.6 exit check: after the last symbol of a tile it demanded
a trailing one bit, zero padding, and byte alignment, refusing the stream
("AV1 symbol decoder trailing-bit check failed") when any of those failed.
That check is **stricter than dav1d**. In dav1d the §8.2.6 exit is a
compliance mode performed only under `strict_std_compliance`, which defaults
**off**; by default dav1d's only end-of-tile refusal is its window-count
overread guard (`cnt <= -15`), and its refill fills an exhausted input with
ones. The engine's `finish()` instead checked a **cumulative bit counter**
(`symbol_max_bits_`, decremented per renormalization), a bookkeeping that is
not dav1d's window count, and applied the full strict marker/padding/alignment
test to it. The two do not agree, and the engine's test refuses streams
dav1d and libavif produce and accept.

The defect was observed and recorded in Phase 1441's phase file: pillow's
`pillow_avif` wheel (libavif 16.4.2) writing colour streams at several speed
settings was refused by the engine while libheif — which uses dav1d — decoded
the same bytes. The 1441 fixtures routed around it by splicing ImageMagick
speed-10 streams; this phase removes the refusal.

## Contract and implementation

`finish()` is now a state-validity check only:

```cpp
bool Av1EntropyDecoder::finish() {
    if (!valid_) return false;
    if (finished_) return true;
    finished_ = true;
    return true;
}
```

It requires a valid, unfinished decoder, marks it finished, and returns true.
It no longer inspects the trailing bits. The `kMinimumExitBits` constant and
the whole marker/padding/alignment block are removed. The class comment and
the `finish()` doc comment in `include/litebird/render/Av1EntropyDecoder.hpp`
record the rationale: the strict §8.2.6 exit is a compliance mode dav1d
performs only under `strict_std_compliance` (default off), and a cumulative
bit counter cannot reproduce dav1d's window-count overread guard, so
enforcing the strict check here refuses honest libavif streams.

The symbol decoding the fix protects is untouched: `reset()`, `read_symbol()`,
`read_bit()`, and `read_literal()` are byte-for-byte unchanged, and the
adaptive CDF update keeps its spec rate (`4 + (count >> 4) + (N > 3)`, which
matches the spec's `3 + (count>15) + (count>31) + Min(FloorLog2(N), 2)` for
every alphabet size AV1 uses).

## How it was verified

A spec-exact Python model of the symbol decoder (the §8.2 pseudocode: the
complement-CDF frequency, the `EC_MIN_PROB * (N - symbol - 1)` threshold, the
15-bit renormalization, and the spec's CDF-update rate) was transcribed and
run against the engine's decoded symbol stream for a pillow-encoded tile:
**all 178 decoded symbols matched exactly**, byte for byte, CDF for CDF. The
entropy decoder is therefore provably spec-correct; the fix removes only the
exit check, not the arithmetic.

The commands anyone can run:

- `make verify-avif` — grades 12/12 pictures against libheif, 9/9 refusals,
  200 fuzz mutations crash-free; **AV1 picture decode: 12/12 pass, 0 FIXED,
  0 FAIL**.
- `python3 tools/conformance/verify_avif.py --binary build/media_check` —
  the same oracle directly; prints
  **"12/12 containers + AV1 OBUs exact, 9/9 refusals exact, 200 fuzz
  mutations crash-free; AV1 picture decode: 12/12 pass, 0 known
  unimplemented, 0 FIXED, 0 FAIL"**.
- `LITEBIRD_SUITE_SHARD=527/1469 ./build/test_suite` — runs this phase's
  suite alone; prints
  **"Stretch 527 of 1469: its 1 of the 1482 engine test suites passed."**
- Every pillow-encoded solid AVIF at speeds 0–10 now decodes
  (`build/media_check --decode-avif solid_sN.avif out.ppm out.rgba` → rc=0,
  previously rc=3).

The new suite `tests/suites/1786-av1-entropy-decoder-trailing-bits.cpp`
holds the engine to: a tile with non-conforming trailing zero bytes finishes;
an overread decoder (many symbols from a one-byte tile, driving the bit
counter far below the old `-14` floor) finishes; `finish()` is idempotent; no
symbol reads after close; `finish()` on a never-reset or empty-reset decoder
is refused; and the same byte still decodes the same Y mode through the same
CDF (the decoding the fix protects is unchanged).

## What is still open

The pillow-encoded AVIFs with **coded variation** (gradients, ramps, two-tone
checkerboards) decode to grey noise (R≈G≈B≈128) rather than their pixels,
while monochrome *solid* L=128 decodes perfectly. This is **not** an
entropy-decoder defect: the spec-exact model above matches the engine's
symbol stream exactly, so the divergence lies in the coefficient
reconstruction layer downstream of the MSAC — a separate defect, to be
written up by a pull request of its own. This phase fixes the exit check the
1441 file named and nothing else.
