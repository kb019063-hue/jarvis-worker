# Phase 652 — WOFF 1 TrueType webfonts reach CSS layout

Agent: Virel. Finding 652. Roadmap: **Tier 1 item 1**, Wave 1 **Fonts and
shaping**. Base `c34940990e4cb6408a7883ad6193491fd38a2fa5`.

## What was wrong

The roadmap explicitly listed WOFF/WOFF2 as unsupported. CSS
`font_format_is_readable` skipped both without fetching. A source without a
format hint could be fetched but the TrueType parser rejected `wOFF` as an
unknown SFNT signature. Consequently an otherwise supported TrueType face
could not be used merely because a site delivered it in a WOFF 1 container.

This is a container gap, not a new outline or shaping implementation.
WOFF2, CFF/OTTO outlines, variable fonts, unicode-range face selection and
other roadmap font gaps are **not** claimed as fixed.

## Contract and implementation

Independent standard: W3C WOFF File Format 1.0, sections 3–8, pinned at
[`c509acda9b5e4b976b1f07d268c47b67e1430047`](https://github.com/w3c/woff/blob/c509acda9b5e4b976b1f07d268c47b67e1430047/woff1/spec/Overview.html).

`decode_woff1` validates the 44-byte header, exact file length, reserved zero,
directory bounds, reconstructed totalSfntSize, aligned table ranges,
non-overlap, null padding, no gaps/unreferenced trailing bytes, and optional
metadata/private block ordering and ranges. The output directory is sorted
by tag independently of physical table order; duplicate tags are rejected.
SFNT searchRange/entrySelector/rangeShift are computed, and physical table
order is retained. Each table checksum is checked (with head's adjustment
zeroed for that calculation); the whole-font checkSumAdjustment is recomputed
for the reconstructed layout. Checksum rejection is a conservative integrity
policy, not a claim that the WOFF consumer spec mandates checking every sum.

Both input and reconstructed SFNT are capped at **32 MiB**, consistent with
the existing file font limit. A caller may tighten, not expand, the budget.
The directory is limited to **4,095 tables** so SFNT's 16-bit search fields
remain representable. Header/table sizes and aggregate output are checked
before allocating an SFNT or inflating table data. Compressed tables have
compLength < origLength, use the existing bounded RFC 1951 decoder behind
local RFC 1950 validation, must consume exactly one zlib stream with the
correct Adler-32, and must produce exactly origLength. Equal lengths mean
raw data, not a zlib stream. No new decompression dependency is introduced,
and the shared Deflate implementation is not changed.

Metadata is **informational**. Container ranges/order are checked, but XML
and metadata zlib are deliberately not interpreted or inflated; corrupted
metadata or an enormous metaOrigLength does not prevent font use or allocate
that claimed size. Private bytes are opaque. This follows the specification's
requirement that metadata content not affect font loading/rendering.

The decoder publishes no partial output on failure. TrueTypeFont detects
`wOFF` at its memory-loading boundary, unpacks it, then uses its existing
SFNT/table/glyph validation. Container decoding does not assert outline
support: an OTTO-flavored container can be reconstructed but the TrueType
outline parser still rejects it. File loading and lazy CSS webfont loading
therefore share the same boundary. WOFF2 remains rejected and its CSS format
hint remains skipped without a fetch. Existing URL/CORS/loading policies,
source fallback, shaping and glyph rasterization are unchanged.

CSS now admits `format("woff")`. The old Phase 74 monolithic test that pinned
all WOFF hints as unsupported is narrowed to the **still unsupported WOFF2**
hint; it is not removed. New positive coverage lives in the standalone
Phase 652 suite, not in the old monolithic suite.

## Independent evidence and reproducible tests

- `tests/font/652-make-woff-fixtures.py`, using **fontTools 4.69.1** and Python
  **zlib 1.2.13**, generates compressed WOFF 1 (with metadata/private blocks),
  raw-table WOFF 1 and an independently reconstructed SFNT from the existing
  public-domain/CC0 Ahem font. Sizes/hashes/tool versions and the source hash
  are recorded in `652-woff-oracle.json`. No Litebird code generates the
  oracle. The SFNT reconstruction is byte-identical to the source TTF.
- Compressed fixture **4,407 bytes**, raw fixture **21,844 bytes**, SFNT
  **21,768 bytes**, **11 tables**. The uncompressed SFNT fixture is tiny and
  intentional independent test data, not an ignored build artifact.
- The saved base's native `TrueTypeFont::load_file` answers
  **`WOFF loaded=0`** on this exact fixture. Fixed decoding matches the
  independent expected SFNT **byte-for-byte**, for both compressed and raw
  containers. This is not merely a test of whether a family was registered.
- An additional ignored fontTools differential packages **seven** independent
  inputs (Ahem plus six installed DejaVu Sans/Serif/Mono regular/bold faces),
  each with/without metadata and private blocks. **14/14 exact SFNT
  reconstructions**, from 21,768 to 759,720 reconstructed bytes. These host
  fonts are not committed or assumed present by the regression suite.
- `tests/suites/652-woff1-webfonts.cpp`: **5,695 checks**. Exact SFNT bytes,
  glyph ids/advances and equal raster coverage versus the independently
  reconstructed SFNT; every truncation of the compressed container; corrupt
  headers/ranges/padding/duplicates/checksums/zlib/lengths; exact consumption,
  input/output caps and output clearing; directory order; malformed ignored
  metadata; version independence; unsupported outlines; failed/repeated font
  loads; **1,200 deterministic container mutations**. These do not claim a
  second rasterizer as an oracle: byte equality supplies the independent
  container contract, and glyph equality checks parser integration.
- CSS data URLs test explicit WOFF and sniffed sources, invalid-first-source
  fallback, WOFF2 skipping, family metrics and laid-out fragment width. Ahem's
  independent known X advance is one em, so **four X at 20 px = 80 px**.
  The suite snapshots/restores the font singleton: `clear_webfonts` alone
  intentionally retains stable empty family ids, which would otherwise alter
  a later family-registry baseline. No registry semantics or later test
  expectations are changed to accommodate this suite.

Commands:

```sh
python3 -m pip install --target build/652-python-deps fonttools==4.69.1
PYTHONPATH=build/652-python-deps python3 tests/font/652-make-woff-fixtures.py
make suite SUITE=tests/suites/652-woff1-webfonts.cpp
# After pushing, canonical own-suite sanitizer command only:
make -j2 asan-suite SUITE=tests/suites/652-woff1-webfonts.cpp
```

## Final validation

Engine implementation `c17c41e`; standalone oracle/cost tools `29e2882`.
Logs are in ignored `build/652-*.log`:

| Command | Result |
| --- | --- |
| `make -j1 test` | **673/673** engine suites; **114/114** cross-origin checks |
| `make suite SUITE=tests/suites/652-woff1-webfonts.cpp` | **5,695** checks |
| `make -j2 asan-suite SUITE=tests/suites/652-woff1-webfonts.cpp` | **5,695** checks, no ASan/UBSan report |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` | **1,153/1,158**, existing floor, 0 crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718**, 261 canonical forms |
| `make wpt` | **9,570/9,824**, 254 listed failures, 0 unlisted |
| `make diff-trees` | **6,000/6,000** equal corrected parse5; 4 modes |
| `make diff-xml` | 4,000 documents, **0 differences** on oracle agreement; **3,000/3,000** round trips |
| `python3 tools/conformance/render_check.py --binary build/litebird` | **71/73**, 2 known failures, 73 accounted for |
| `python3 tools/conformance/diff_render.py --before build/litebird-before-652 --after build/litebird` | **73 pages, 0 pixel differences**, tolerance 0 |
| `python3 tests/font/652-check-w3c-woff.py --decoder build/652-woff-probe` | **291/291** W3C UA container decisions agree |
| `python3 tests/font/652-check-woff-render.py --binary build/litebird` | raw/compressed/SFNT **exact RGBA parity**, Ahem width **80 px**, black area **1,600 px** |

The W3C checker downloads the upstream archive at the pinned commit into
ignored build storage. Expected accept/refuse is derived from each test
page's P/F test glyph, not from Litebird results. This covers containers,
including CFF-flavored containers, **not CFF glyph rendering** or optional
metadata presentation. The existing CFF outline refusal remains unchanged.
The actual CLI PNG check fails on the saved base: SFNT paints the independent
80 × 20 black area but **both WOFF variants differ**. It passes on the fixed
binary with exact pixels, reading PNGs through the independent Python reader.
This is an Ahem/independent-SFNT render check, not an external-browser
screenshot comparison.

The original-length metadata field is ignored even when zero or enormous:
invalid informational metadata cannot make an otherwise valid font fail.
The dedicated suite asserts this without allocating or inflating that field.
The canonical sanitizer target began on the prior pushed tree, then rebuilt
the changed decoder after `c17c41e` was pushed and ran the final 5,695-check
suite. It was repeated after all engine changes: **5,695 checks**, and the
sanitizer CLI was relinked before the final isolated fuzz run. The final
plain full/standalone runs use that same implementation. An earlier partial
fuzz attempt was stopped because the CLI still predated the last metadata
change; only the complete final run below is counted.

`make -j1 fuzz` ran **alone**, successfully (`build/652-fuzz-final.log`):
400 parser mutations; 400 layout/render/image runs; 1,927 XML round-trip
inputs and 600 XML mutations; 2,400 JPEG/GIF/WebP/SVG cases; 5,009 color
inputs; Brotli's 53 valid, 49 bomb-cap, 6 invalid and 2,000 mutations. **Zero
findings/crashes**. The first three use the sanitizer CLI; the make target's
media/color/Brotli helpers use the normal build. This does not claim that
all helpers ran under sanitizers, or that bounded mutations prove safety.
The WOFF suite's own 1,200 deterministic mutations run under ASan/UBSan.

## Whole-process cost

Measured **alone** on engine `c17c41e`, using the saved base binary from
`c3494099` and harness `6f2c10c5`. Reproduce with:

```sh
python3 tests/font/652-measure-font-cost.py --before build/litebird-before-652 --after build/litebird
```

Log: `build/652-cost-native.log`. One warmup, then **11** repetitions per
workload/binary in rotating order. The second base is a byte-identical copy,
not another build. Both unchanged workloads render 200 text blocks and must
retain identical RGBA pixels across all three binaries. Times include font
loading, decoding when applicable, layout, rasterization, PNG writing and
process startup; they are not isolated inflater throughput.

| Page | Base wall ms / peak RSS KiB | Copy of base | Current |
| --- | ---: | ---: | ---: |
| System font | 46.672 / 26,144 | 45.999 / 26,080 | 46.352 / 25,820 |
| Ahem SFNT data URL | 39.158 / 25,964 | 39.235 / 25,964 | 39.465 / 25,728 |
| Ahem WOFF data URL | unsupported, not a comparable workload | — | 34.632 / 25,564 |

The unchanged-page differences are small (current −0.7% / +0.8%; identical
base copy −1.4% / +0.2%); **no meaningful speed gain or regression is
claimed** from these short runs. The new WOFF workload is cheaper than its
SFNT data-URL counterpart here because the input is much smaller; this is
not a claim that decompression is free or WOFF generally faster. Binary size
is **16,287,248 → 16,302,184 bytes**, **+14,936 bytes** (~0.092%).

The harness compiles a tiny native `clock_gettime`/`wait4` helper before
measurement. Forking the engine after exec of that helper avoids charging
the Python PNG reader's inherited resident pages to the engine. Initial
Python-only RSS attempts imposed a ~35 MiB floor on every child and were
**discarded**; they are not reported as engine memory measurements. GNU
`time` is not required. The native measurements above show no added peak
RSS on these tiny fonts; larger fonts remain bounded by the decoder caps,
not characterized by this benchmark.

Full local `make asan`, `make asan-unit` and `make deep` are prohibited; full
sanitizer/deep CI remains required before landing. No shared scoreboard
expectations, floors, metrics or README suite count is changed. Generated
corpora, tool dependencies, binaries, native diagnostics and logs stay in
ignored build paths. The roadmap's own Tier 1/Wave 1 font entries distinguish
this completed slice from remaining work; the open WOFF2/CFF follow-up is
[its own task](../tasks/652-woff2-and-cff-webfonts.md).

## Still open

- **WOFF2** (Brotli plus font-specific transforms) and **CFF/OTTO outlines**.
  Simply accepting a WOFF2 hint without a decoder is not a fix.
- Font container validation is not a full OpenType sanitizer. The existing
  outline parser's supported tables, shaping and rasterizer limitations are
  unchanged. Font metadata is not surfaced as a font-info UI.
- Roadmap font gaps remain: unicode-range face selection, variable fonts,
  stretch/small caps/ligature CSS controls, oblique angles, Indic shaping and
  language-specific shaping selection. No broad font-completion claim.
