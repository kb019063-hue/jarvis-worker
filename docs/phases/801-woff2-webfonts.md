# Phase 801 — WOFF 2 TrueType webfonts reach CSS layout

Task: ROADMAP Wave 1 item 1 / AGENTS row 80 (`docs/tasks/652-woff2-and-cff-webfonts.md`).
Scope cut as that task allows: TrueType outlines only; CFF/OTTO refused at
the outline layer with a recorded reason; collections refused with reason.

## What was wrong

CSS `format("woff2")` was skipped without fetching and WOFF 2 bytes that
reached `TrueTypeFont::load_memory` failed the SFNT signature check. The
task's acceptance forbade merely admitting the hint: independent WOFF 2
reconstructions and end-to-end glyph/layout/raster checks had to exist
before the guard moved. See `docs/findings/801-woff2-sources-were-never-loaded.md`.

## Contract and implementation

The contract is the W3C WOFF 2 container as its own test generators pack
it, the reference decoder of the specification's editors, and fontTools
4.69.1 agree on it, pinned in the PR's pinned-contract comment and in the
oracle's docstrings:

- 48-byte header: `wOF2`, flavor, length == file size, numTables != 0,
  reserved == 0. `totalSfntSize` and `metaOrigLength` are informational and
  validated by nobody; `totalCompressedSize` bounds the compressed block.
- Directory: flags = tagCode6 | transformVersion << 6 (code 63 carries a
  4-byte tag; 63 known tags), Base128 `origLength`, `transformLength` iff
  transformed (`#conform-mustIncludeTransformLength`), transformed `loca`
  must carry `transformLength` 0 (`#conform-transformedLocaMustBeZero`) and
  `origLength` == (indexFormat ? 4 : 2) * (numGlyphs + 1)
  (`#conform-OriginalLocaSize`). For `glyf`/`loca` any version but 3 is a
  transform; for every other table, version 0 is the null transform.
- 255UInt16 (all three encodings legal) and UIntBase128 (<= 5 bytes, no
  leading 0x80, no value above 2^32-1).
- Transformed `glyf`: version/flags/numGlyphs/indexFormat + seven stream
  sizes that must fill the block; per glyph, empty/composite/simple with
  Triplet point deltas, explicit bounding boxes
  (`#conform-mustHaveCompositeBBox` on composites; an explicit bbox on an
  empty glyph refuses), REPEAT flag re-expansion and 4-byte per-glyph
  padding. Transformed `hmtx`: flags bits 2-7 zero
  (`#conform-reservedFlagsMustBeZero`); the advance array is always
  present, a set bit omits that lsb array (derived from xMin), and omitting
  nothing is refused (`#conform-transformFlagsMustBeSet`).
- Blocks: compressed stream at directory end, 4-byte padding of null bytes;
  metadata at the next boundary, padded only when private data follows
  (`#conform-metadata-noprivatepad` ends the file exactly otherwise).
  Duplicate tags refuse; `ttcf` refuses; the flavor must describe the
  outlines carried (header-flavor-001/002). An uncompressed/file ratio
  above 100 refuses before inflation. Metadata is never inflated or
  interpreted.
- Reconstruction: canonical SFNT with the directory tag-sorted, blocks in
  stream order (transformed `loca` immediately after its `glyf`, as the
  reference decoder emits), per-table checksums and
  `head.checkSumAdjustment` over the whole file.

`src/render/Woff2Decoder.{hpp,cpp}` (`decode_woff2`, mirroring
`decode_woff1`) implements that contract; `tests/font/801-woff2-oracle.py`
is the readable specification oracle it mirrors rule for rule.
`TrueTypeFont::load_memory` sniffs `wOF2` (0x774f4632) beside `wOFF`;
`DocumentStyles` admits `format("woff2")`. A generic container decoder is
not an OpenType sanitizer or a CFF renderer: outline support checks and
source fallback stay exactly where they were.

## Independent evidence and reproducible tests

Everything golden is generated independently of the engine and re-verifies
against the reference decoder on every run (fix any path and the generator
refuses to write a golden):

```sh
pip install --break-system-packages fonttools==4.69.1 brotli
python3 tests/font/801-make-woff2-fixtures.py
# 36 fixtures (13 accept, 23 refuse) written
g++ -std=c++20 -O2 -Wall -Iinclude tests/font/801-woff2-probe.cpp \
    src/render/Woff2Decoder.cpp src/net/Brotli.cpp src/net/BrotliTables.cpp \
    -o build/801-woff2-probe
python3 tests/font/801-check-woff2-oracle.py --decoder build/801-woff2-probe
# fixtures: 36 agree, 0 mismatched
# W3C Format corpus: 193 agree, 103 out of scope, 0 mismatched
```

- 13 accept fixtures: fontTools compressions of the W3C reference fonts
  (default, null, and glyf/loca/hmtx transforms, composite outlines) plus
  hand-packed edges (all three 255UInt16 encodings at 506 points, long
  loca, explicit bbox, unknown tag, `loca`-before-`glyf`, hmtx flags 2 and
  3, unpadded metadata). Each golden is byte-equal to the reference
  decoder's reconstruction, except `801-crafted-loca-first`, recorded in
  the manifest: the reference writes a wrong `loca` directory offset for
  that input and the W3C contract only requires acceptance.
- 23 refuse fixtures: bad signature, length mismatch, reserved and
  numTables violations, missing transformLength, Base128 leading zero and
  overflow, duplicate tags, extraneous bytes, `ttcf`, flavor/outline
  mismatches, hmtx flags 0/255/trailing, `loca` transformLength 4,
  glyf/loca transform mismatch, empty-glyph bbox, composite without bbox,
  padded metadata without private data, Brotli garbage, a 3 MB ratio bomb
  and a truncated transformed stream. Each refusal carries the
  `#conform-*` rule id in `801-woff2-oracle.json`.
- The W3C Format corpus (296 cases of `w3c/woff2-compiled-tests`, graded
  against `testcaseindex.xht`) agrees on 193 with zero mismatches; the 103
  out-of-scope cases are the metadata stream's content rules (compression,
  metaOrigLength, XML well-formedness, encoding, schema), never inflated
  here, as WOFF 1 chose in Phase 652.
- Known reference-decoder quirks we do not copy: it derives no xMin from an
  untransformed `glyf` (hmtx transform alongside a raw `glyf` fails there
  and succeeds here), and its `loca`-first offset bug above.

## Final validation

The whole battery of "What "done" means", run on the merged tree:

| check | result |
| --- | --- |
| `make test` | 812 suites pass; `WOFF 2: 1881 checks passed` |
| `make conformance` | DOM tree-construction 1973/1973 |
| `make js-conformance` | everyday 90/90; full corpus 1154/1158 (standing score) |
| `make dom-conformance` | 678/678 |
| `make url-conformance` | 1188/1188 |
| `make xml-conformance` | 1718/1718 |
| `make wpt` | 9570/9824; 254 fail as listed, 0 unlisted |
| `make diff-trees` | 1500/1500 trees equal to parse5 |
| `make diff-xml` | 3000/3000 round-trip |
| `make fuzz` | 57 curated + 150 mutations, 0 findings; controls 4/4 |
| `make asan-suite SUITE=tests/suites/801-woff2-webfonts.cpp` | 1881 checks pass, ASan/UBSan clean |
| `tools/ci/check_suites.py`, `tools/ci/check_docs.py` | clean |

## Still open

CFF/OTTO outlines are refused with a reason, not rendered (a CFF renderer
is its own task); TrueType collections are out of scope; metadata display
is the display layer's. The W3C metadata-validity cases stay out of scope
until then, and are counted as such, never as agreement.
