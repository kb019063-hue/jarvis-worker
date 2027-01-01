# AVIF, still: an AV1 intra-frame decoder.

**AVIF, still: an AV1 intra-frame decoder.** The container is read since Phase 172 ([`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), finding 172): `AvifContainer` parses `ftyp`, `pitm`, `iloc`, `iinf`/`infe`, `iprp`/`ipco`/`ipma`, `ispe`, `pixi`, `av1C` and `colr`, bounds-checks every length and offset against its parent, and hands back the primary `av01` item's bytes, its size, its bit depths and its decoder configuration. 200,000 mutated files through it under ASan and UBSan: no crash.

**Phase 218** ([`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md)) adds the CI-enforced differential oracle `make verify-avif` (`tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json`, `media_check --probe-avif`/`--decode-avif`/`--fuzz-batch avif`, also wired into `asan-verify`) with an independent ISO-BMFF + AV1 §5.3 OBU parser, 6 committed libheif-verified AVIF fixtures + 3 live libheif patterns, 8 hostile/malformed/unsupported refusals, 200 deterministic fuzz mutations, 5 negative controls, and an end-to-end `<img src="data:image/avif;base64,...">` `known_failure` reftest in `tests/render/reftests.json` — grading any future AV1 decoder pixel-by-pixel against libheif RGBA (`KNOWN` -> `FIXED` gate). What is still missing is the picture: there is no AV1 decoder, so `ImageDecoder::decode` returns `nullptr` for an AVIF and both the unit test and `verify-avif` / `reftests.json` assert that on purpose, so the day one lands they flip and say the row is done. AV1 is not VP8: `Vp8Decoder.cpp` is 1,451 lines and 583 of tables for a much smaller codec, so this is several sessions, not one. The AV1 specification's own §9.4 lists the default CDF tables normatively, which is where `Vp8Tables.cpp` took VP8's from RFC 6386 — take them from there, not from libaom. Alpha is a second `av01` item marked by an `auxl` reference (`iref`/`auxC`, not read here); a tiled image's primary is a `grid` item (refused, `Unsupported`); a sequence (`avis`) keeps frames in a track, not in `meta`; `irot`, `imir` and `clap` change presentation and are not read

**#565** (3 December 2026) puts the first parts of that decoder on `main`, and no picture: `Av1Decoder` (the OBUs and the reduced still-picture sequence header, the frame header, the tile grid and the tile-group spans), `Av1EntropyDecoder` (the arithmetic symbol reader), `Av1CdfTables` (default CDF tables, with their contexts) and `Av1TileEntropyDecoder` (the syntax of a 4x4 block and its luma coefficients, by its last two commits): 2,648 lines in `src/render/Av1*.cpp`, with six suites, `tests/suites/565-av1-*.cpp`. `ImageDecoder::decode` still returns `nullptr` for an AVIF, and `make verify-avif` still says "AV1 picture decode: 0/9 pass, 9 known unimplemented". It was merged between two watches with no phase file and no finding, and without a change to this text. What is still open is said only in the text of the pull request, which is older than its last commits: the rest of the CDF tables, the partition tree, the neighbour context, intra prediction, the transforms and reconstruction, the filters, pixel conversion, and the call from `ImageDecoder`. This paragraph is the landing session's, written so that the next reader does not begin a decoder beside the one that is there; its agent has been asked for the write-up.

**#565's write-up** landed late (PR #745, `docs/phases/745-the-av1-decoder-had-a-symbol-reader-and-no-picture.md`,
`docs/findings/745-the-decoder-verified-structures-and-no-pixels.md`).

**#745** (20 December 2026) lands the picture. The oracle-first route the
sketch asked for was followed: `tools/conformance/av1_oracle.py` decodes
every corpus fixture to pixels verified against libheif, and
`src/render/Av1IntraDecoder.cpp` is its 1:1 C++ port over the #565
layer, wired into `ImageDecoder::decode`. `make verify-avif` is **9/9
PASS** (six committed fixtures plus three live libheif encodings), the
refusals and fuzz halves are unchanged, the two `745-avif-*` suites pin the
pixel path, and the AVIF `known_failure` reftest row is flipped and
measured. **Still open:** nothing in scope — alpha (`auxl`), `grid`/tiled
images, animations (`avis`) and `irot`/`imir`/`clap` remain out of scope and
refused with a reason, as is right for a still-picture task. The row is done.

**#1736** (28 December 2026) takes the 1D transform blocks the reduced tx set
can name ([task](1736-a-1d-transform-block-is-refused.md),
[phase](../phases/1736-the-av1-decoder-refused-1d-transform-blocks.md),
[finding](../findings/1736-a-1d-transform-block-was-refused-whole.md)): a still
using them was refused whole, and behind the refusal sat the CDF adaptation
rate, a missing superblock loop, a doubled rectangular pre-scale, transposed
context offsets and prediction edges that read undecided samples. All fixed;
thirteen stills now match a filter-free reference decode sample for sample,
`make verify-avif` stays 12/12, and `tests/suites/1736-avif-1d-transform-decode.cpp`
pins two pictures that were refused. Loop filters remain unapplied.

## Files

`src/render/AvifContainer.cpp`, `include/litebird/render/AvifContainer.hpp`, `src/render/ImageDecoder.cpp`, `tools/media_check.cpp`, `tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json`; the picture: `src/render/Av1IntraDecoder.cpp`, `src/render/Av1SpecTables.cpp`, `src/render/Av1CdfTables.cpp`, `tools/conformance/av1_oracle.py`, `tools/conformance/gen_cpp_tables.py`, `tests/suites/745-avif-*.cpp`

## Described in

[`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), section 4; [`docs/findings/172-the-box-was-read-as-a-picture.md`](docs/findings/172-the-box-was-read-as-a-picture.md); [`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md); [`docs/phases/745-the-av1-decoder-had-a-symbol-reader-and-no-picture.md`](docs/phases/745-the-av1-decoder-had-a-symbol-reader-and-no-picture.md), [`docs/findings/745-the-decoder-verified-structures-and-no-pixels.md`](docs/findings/745-the-decoder-verified-structures-and-no-pixels.md); [`docs/phases/745-the-av1-intra-frame-decoder.md`](docs/phases/745-the-av1-intra-frame-decoder.md), [finding 745](docs/findings/745-the-y-increment-stops-at-the-y-deltas.md); the AV1 specification §9.4 (default CDF tables), ISO/IEC 14496-12 (the box structure), ISO/IEC 23000-22 and the AV1 Image File Format specification

## Note

The row used to be one word, which read as one task and is several. The oracle (`make verify-avif`) is now in CI and ready to grade any AV1 intra-frame decoder pixel-by-pixel against libheif, and since Phase 745 it grades the one that is there — 9/9. The decode is the specification's decode: the goldens are derived from the specification text and the libheif-verified oracle, never from a reference decoder's output; libaom and dav1d were corroboration for the text's quirks, not the source of a value. `src/render/AvifContainer.cpp` (`Walk`)
