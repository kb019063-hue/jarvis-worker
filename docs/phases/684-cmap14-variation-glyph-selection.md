# Phase 684: cmap14 selects a glyph within the chosen font

## What was wrong, and what this slice does not claim

ROADMAP Tier 1 fonts / Wave 1 still lists variation-sequence and cluster
fallback. The first prerequisite was missing: the TrueType loader chose an
ordinary cmap format 12 or 4 and stopped scanning. It never read the
supplementary format 14 Unicode Variation Sequences table. Shaping therefore
ignored a supported selector rather than choosing the alternate glyph, and
`FontRenderer` could send a selector through independent family matching,
splitting the base/selector across faces before shaping saw the pair.

This phase implements **within-selected-face variation glyph selection**.
It does **not** choose another family because the selected face lacks that
sequence. Grapheme/variation fallback across families, script-specific
matching beyond existing itemization/preprocessing, and broader loading /
cache lifecycle remain open. In particular, a UVS-only base without ordinary
cmap coverage does not make a named family eligible through `face_for` yet.

## What changed

- Continue scanning the cmap encoding records after finding format 12,
  preserving its priority over format 4, and recognize optional platform 0,
  encoding 5, format 14. It supplements rather than replaces ordinary cmap.
- Validate the entire optional table before publishing an offset: declared
  length stays inside cmap; 260 legal, strictly sorted selectors maximum;
  default/non-default offsets cannot point into the record header; counts
  fit their declared subtable; each mapping/range is sorted, disjoint within
  its array and scalar-valued; glyph IDs are bounded by `maxp`. Bad optional
  data is ignored without making an otherwise usable font disappear.
  Exact same-kind array aliases are accepted and validated once; partial
  overlaps are refused to prevent repeated-scan amplification. A temporary
  descriptor vector holds at most 520 arrays, not one entry per mapping.
  Mapping scans are bounded by disjoint table bytes plus the selector-bound
  descriptor comparisons; there is no expanded variation map or per-mapping
  allocation. Partial-overlap refusal is an explicit defensive policy.
- `variation_glyph_index(base, selector)` binary-searches the validated
  records and default ranges / explicit mappings. Default UVS returns the
  ordinary cmap glyph; non-default UVS returns its variant. Zero means
  unsupported, not a family-selection instruction. Ordinary `glyph_index`
  and legacy one-codepoint APIs remain one-codepoint APIs.
- During normalization Round 1's existing selector-containing clusters,
  consume supported selectors and carry the selected glyph with the base
  slot. Unsupported, standalone and repeated selectors retain the existing
  default-ignorable behavior. Preserve cluster indices. Mark ordering and
  Round 3 recomposition can still replace a mapped mark/base with a covered
  ordinary composite, as HarfBuzz does; choosing a variant only after
  recomposition would be wrong for `A + ring + VS`.
- Feed the mapped glyph to GSUB/GPOS and preserve the font's own advance.
  Keep selectors with the previous face just as join controls already were,
  so a selector cannot independently fetch a different subset face. Suppress
  selectors in the bitmap-only fallback as well. No decoration changes.

The optional offset is reset on every `load_memory`, including rejected
loads. It lives in the font's owned bytes; no new cache identity or ownership
scheme is introduced. Within-array order/offset/glyph validation is not a
claim to validate all OpenType semantic constraints: overlapping default
and non-default sets are not separately diagnosed; default takes priority.

## Independent evidence

`tests/font/684-make-variation-fixture.py` uses **fontTools 4.69.1** and
**uharfbuzz 0.52.0 / HarfBuzz 12.1.0**, not the engine, to build/read back the
fixture and publish exact glyph IDs, advances, UVS mappings, file hashes and
six-field shaping rows in `684-variation-oracle.json`. Source is the existing
public-domain/CC0 Ahem (notice in `tests/font/README.md`). Ordinary advances
are 20px; two alternate glyphs advance 40px and 60px, with the same solid
20px-square outlines. Both BMP format 4 and full-Unicode format 12 coexist
with format 14, including a compressed default range.

Byte-identical regeneration checked both the font and manifest. The
HarfBuzz cmap implementation was also read at pinned source commit
**2a992dd7a061806e6e502514f4f8844935735fc7** (`src/hb-ot-cmap-table.hh`);
independent executable output, not that source read, supplies the expected
rows. This is not a claim to port its entire sanitizer/shaper.

```sh
python3 -m pip install --target build/684-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/684-python-deps python3 tests/font/684-make-variation-fixture.py
# After make all, link the existing adapter with all its dependencies:
g++ -std=c++20 -O2 -Iinclude tools/shaping/probe.cpp \
  build/render/FontRenderer.o build/js/StringUnicodeTables.o \
  build/render/WoffDecoder.o build/net/Deflate.o -o build/shaping-probe
PYTHONPATH=build/684-python-deps python3 tests/font/684-check-variation-shaping.py --live-harfbuzz
python3 tests/font/684-check-variation-render.py --binary build/litebird
make -j2 suite SUITE=tests/suites/684-cmap14-variation-glyphs.cpp
# Canonical own-suite sanitizer only, after push:
make -j2 asan-suite SUITE=tests/suites/684-cmap14-variation-glyphs.cpp
```

The existing `make build/shaping-probe` target fails to link because it omits
WOFF's dependencies. This was discovered, not fixed in passing: the new
[tooling task](../tasks/684-shaping-probe-woff-link.md) records the failure.
The explicit adapter link above succeeds against saved base and current.

## Results so far

Engine **ff8e7469**, saved base **71a15c5**:

- Exact six-field glyph/advance/offset/cluster comparison **5/15 → 15/15**,
  with both committed oracle and a live HarfBuzz rerun agreeing.
- Real CLI independent PNG ink-extent/area checks **4/11 → 11/11**. Each
  case requires known advance-derived ink bounds and **1,200 black pixels**,
  not just equality of two engine paths. Cases cover ordinary/default,
  non-default, supplementary base and selectors (including last selector),
  unknown/unmapped/repeated selectors, precomposed text and RTL. This is not
  an external-browser screenshot comparison.
- Standalone suite **540 checks**: the complete HarfBuzz manifest, direct UVS
  lookup, malformed counts/offsets/selector order/scalar ranges/glyph IDs,
  truncated lengths through the record header while surrounding SFNT bytes
  remain present, reload reset, selected-face no-fetch trap, shaped bitmap
  advance/UTF-8 byte clusters, and actual CSS layout. The font singleton is
  fully restored after the suite.

Logs: ignored `build/684-{suite,shaping-red,shaping-green,render-red,render-green}.log`.
The canonical post-push own-suite ASan/UBSan target passes all **540 checks**
on the same engine, with no sanitizer report (`build/684-asan-suite.log`).
The full local regression run passes on that same engine:

| Gate | Result |
| --- | --- |
| `make -j1 test` | **701/701** engine suites + **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` | **1,153/1,158**, unchanged; 0 crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718**, 261 canonical forms |
| `make wpt` | **9,570/9,824**, 254 listed failures, **0 unlisted** |
| `make diff-trees` | **6,000/6,000** equal corrected parse5 across four modes |
| `make diff-xml` | 4,000 documents, **0 disagreement** where the independent oracles agree; **3,000/3,000** round trips |
| `render_check.py --binary build/litebird` | **73/75**, known AVIF and RTL inline-atomic failures, all accounted for |
| `diff_render.py --before build/litebird-before-684 --after build/litebird` | **75 pages, 0 differences**, tolerance 0 |
| Final live-HarfBuzz and known-ink checks | **15/15** six-field rows, **11/11** CLI cases |
| Existing named-list and failed-source CLI checks | **12/12** and **3/3** |

Logs: ignored `build/684-gate-*.log`, `684-gates-status.log`,
`684-render-{check,diff,final}.log`, `684-shaping-final.log`,
`684-list-render.log` and `684-loading.log`. No baseline suite, expected
corpus result or floor changed. A final array-alias/overlap work bound adds
seven focused checks (valid exact sharing and in-bounds partial overlap),
and its rebuilt focused plain suite passes **547 checks**. Final
sanitizer/broad/fuzz repeats remain pending on that refinement.
The first isolated fuzz run passed on `ff8e7469`, but it is not reported as
the final refined engine's run. Controlled costs remain pending. Full local `make asan`, `make asan-unit` and `make deep` are
prohibited; full CI remains required before landing.

## Cost and remaining limits

Pending controlled before / identical-before-copy / current native wall and
peak RSS, with exact pixel controls and the intentional variant-output
change separately labelled. The parser stores one optional byte offset,
but the current normalization slots and mapped-glyph vector add temporary
per-codepoint storage; no claim of zero shaping cost is made.

Cross-family variation-sequence and grapheme fallback; eligibility of
UVS-only base characters; complete UAX #29 / script-specific matching;
`font-variant-emoji`, platform emoji presentation and Mongolian/Indic
language-system behavior; asynchronous loading, explicit retry APIs,
successful fetch retention across eviction and bounded list-resolution
storage remain open. This phase leaves existing script preprocessing in
place, rather than replacing it with HarfBuzz or claiming Indic shaping.
