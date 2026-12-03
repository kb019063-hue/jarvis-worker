# Phase 661 — the next named font is a fallback

Agent: Virel. Finding 661. Task: **General font-family character and cluster
fallback**, character-level named-list slice, from Phase 656's follow-up.
Roadmap: Tier 1 fonts / Wave 1 Fonts and shaping. Base
`5532856ca10b015cd767aed45fed02cb6bbdb1f0`.

## What was wrong

Phase 656 retained a family list only when one of its faces had a restricted
`unicode-range`. For ordinary lists, resolution stopped at the first known
family. If its selected face lacked a character, `face_for` fell straight to
installed-font fallback instead of the next explicitly named family. A page
asking for `Latin, Symbols` could therefore use a host-dependent face even
when Symbols supplied the exact intended glyph. Failed sources similarly
blocked remaining named families. This was explicitly left open by Phase 656,
not fixed by accepting a font hint or registering another family name.

Two truncated glyph-cache identities were unsafe for an expanded list model:
legacy codepoint keys kept **13 family-id bits**, and shaped keys kept only
**16 folded pointer bits**. Different families 8,192 IDs apart or two live
font objects 1 MiB apart could share a cached glyph. Hash collisions are
allowed, identity collisions are not.

## Contract and implementation

Independent contract: CSS Fonts 4 font matching, effective cmap and first
available font, source snapshot
[`0cbf43ab372183e270a8e84517c3f36e91301fa6`](https://github.com/w3c/csswg-drafts/blob/0cbf43ab372183e270a8e84517c3f36e91301fa6/css-fonts-4/Overview.bs).
After matching a family's supported style/weight, a cmap miss selects the
**next family name**, not a different weight of that same family. Installed
fallback follows only after the named list is exhausted. Generic families
participate where they are mapped on the host.

- Private `text_family_id_for` retains **all known named families in order**,
  removing duplicate IDs; no subset descriptor is needed. Matching uses the
  existing list traversal in `family_face`, its style-before-cmap selection,
  reverse-order composite members and lazy loading.
- Public `family_id_for` returns the **first stable family ID**, including
  lists that previously exposed a private subset-chain ID. Introspection
  (`family_names`, `face_path`, face facts) is not an opaque text list. The
  string-based measurement/shaping/drawing APIs use the full private list;
  the integer overloads refer to the particular family they were given.
- Metrics and baseline calls use the private list too and retain U+0020
  eligibility from Phase 656. Font registration and page clearing invalidate
  resolution/glyph caches as before. Still-live private chains keep their
  family IDs; clearing a page does not renumber installed families.
- Explicit multi-family RTL text now resolves each character against its
  named list. The historical single-unrestricted-family installed-fallback
  run preservation (Arabic around common spaces) is retained. Join controls
  still follow their existing shaping-cluster treatment; this is not a new
  grapheme fallback implementation.
- Both glyph-cache paths use an exact structured key: **full pointer or
  full family ID**, codepoint/glyph, pixels, weight, shear and path kind.
  The unordered map's hash may collide; key equality cannot silently merge
  distinct identities. The existing 4,096-glyph cap remains. Family-font
  ownership across the eight-entry loaded cache is unchanged from Phase 656.

## Independent fixture and render evidence

`tests/font/661-make-list-fixtures.py` uses **fontTools 4.69.1**, never the
engine, to make three small cmap/metric variants of the public-domain/CC0
Ahem font (source notice in `tests/font/README.md`). First covers X, Hebrew
Alef and U+1F600 with 20px advances at 20px; Second covers Y/Hebrew Bet with
40px advances; Third covers XYZ and both Hebrew letters with 60px advances.
All retain the 20 × 20 solid-square outlines. BMP format 4 and supplementary
format 12 cmaps are generated independently. The manifest records exact
readback cmap, advances, family names, sizes and SHA-256 hashes. Family and
*typographic* family names are both set, so direct installed-family tests do
not accidentally register them as Ahem.

`tests/font/661-check-list-render.py` uses the real CLI and an independent
Python PNG reader. Known cmap/advance/outline facts determine expected ink
extent and **1,200 black pixels** for three glyphs. Cases cover second/third
families, reverse order, unknown/duplicate/quoted-comma names, weights,
failed sources, supplementary codepoints, RTL lists and a single-family
positive control. **Saved base: 1/12; implementation: 12/12**, identical
fixture bytes. This is not an external-browser screenshot comparison.

The standalone suite also checks installed named families and generics,
stable introspection, lazy fetch counters, shaped clusters and painting,
240 seeded texts across all six list orders, actual CSS fragment width,
page clearing, and two deterministic cache alias controls:

1. Two genuinely live loaded fonts placed exactly **1 MiB apart**, with the
   same glyph ID but different advances, must not share a shaped bitmap.
2. Two real family IDs exactly **8,192 apart**, with both fonts preloaded,
   must not share a codepoint bitmap. The test registers unloaded intervening
   family entries; it does not parse 8,192 fonts or retain them in the cache.

The font singleton is fully snapshotted/restored, not merely cleared, so
retained empty family names cannot contaminate later suites. No production
registry semantics or existing baseline assertions are weakened for tests.

```sh
python3 -m pip install --target build/661-python-deps fonttools==4.69.1 lxml
PYTHONPATH=build/661-python-deps python3 tests/font/661-make-list-fixtures.py
make suite SUITE=tests/suites/661-font-family-list-fallback.cpp
python3 tests/font/661-check-list-render.py --binary build/litebird
# Only after pushing, canonical own-suite sanitizer command:
make -j2 asan-suite SUITE=tests/suites/661-font-family-list-fallback.cpp
```

## Final checks and cost

Engine implementation `e8291f5`: the rebuilt standalone suite passes
**316 checks**. `make -j1 test` passes **683/683 engine suites** and
**114/114 cross-origin checks**. An initial fixture-generation mistake kept
Ahem's typographic family name even after changing its legacy name, so the
direct installed-family check failed; the generator now sets/readbacks both
name forms. This was a test-data error, not worked around in the registry.
The suite was rebuilt after the seeded probes were added, then the full
plain regression repeated successfully. No production code changed after
`e8291f5`. Seeded probes were varied further in `9a0b6f3` (same 316 checks).
The canonical pushed own-suite ASan/UBSan target passes all **316 checks**
with no sanitizer report. The final current-seed plain repeat and browser /
differential / pixel gates also completed on that same engine:

| Gate | Result |
| --- | --- |
| `make suite SUITE=tests/suites/661-font-family-list-fallback.cpp` | **316** checks alone |
| `make -j1 test` | **683/683** engine suites; **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` | **1,153/1,158**, unchanged floor; 0 crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718**, 261 canonical forms |
| `make wpt` | **9,570/9,824**, 254 listed failures, **0 unlisted** |
| `make diff-trees` | **6,000/6,000** equal corrected parse5 in four modes |
| `make diff-xml` | 4,000 documents, **0 differences** on oracle agreement; **3,000/3,000** round trips |
| `python3 tools/conformance/render_check.py --binary build/litebird` | **73/74**, one recorded AVIF failure, 74 accounted for |
| `python3 tools/conformance/diff_render.py --before build/litebird-before-661 --after build/litebird` | **74 pages, 0 pixel differences**, tolerance 0 |
| `python3 tests/font/661-check-list-render.py --binary build/litebird` | **12/12**, final fixtures; same-script saved base **1/12** |

Logs are ignored `build/661-gate-*.log`, `661-suite-current.log`,
`661-asan-suite.log` and `661-render-*.log`.

`make -j1 fuzz` completed **alone**, successfully (`build/661-fuzz.log`):
400 parser mutations; 400 layout/render/image runs; 1,927 XML round-trip
inputs and 600 XML mutations; 2,400 JPEG/GIF/WebP/SVG cases; 5,009 color
inputs; Brotli's 53 valid, 49 bomb-cap, 6 invalid and 2,000 mutations.
**Zero findings/crashes.** The first three use the sanitizer CLI; stock make
media/color/Brotli helpers use the normal build. Bounded mutation evidence
is not proof of input safety. The focused own-suite range/list/cache cases
run under ASan/UBSan too.

Full local `make asan`, `make asan-unit` and `make deep` are prohibited;
full sanitizer/deep CI remains required before landing.

## Controlled whole-process cost

Measured **alone**, engine `e8291f5` vs saved base `5532856`, using harness
`9a2f58a` and the existing Phase 652 native monotonic-clock/`wait4` helper.
One warmup, then **11 rotating repetitions** per binary/workload, with an
identical copy of base as a noise control. Both scripts include complete
process startup, font loading, layout, glyph rasterization and PNG output;
these are not isolated hash-table or font-matching microbenchmarks.

```sh
python3 tests/font/661-measure-list-cost.py --before build/litebird-before-661 --after build/litebird
python3 tests/font/652-measure-font-cost.py --before build/litebird-before-661 --after build/litebird
```

Logs: `661-cost-list.log`, `661-cost-system.log` in ignored build storage.
Each workload renders 200 text blocks. Unchanged cases require exact RGBA
parity across all three binaries; the named-fallback case **must change**
from base's incorrect installed fallback to the requested named fonts.

| Workload | Base ms / peak RSS KiB | Copy of base | Current |
| --- | ---: | ---: | ---: |
| Named list, first covers all | 42.935 / 26,012 | 41.628 / 26,184 | 44.148 / 26,016 |
| Named fallback (intentionally different output) | 42.414 / 26,012 | 43.026 / 26,072 | 46.677 / 26,024 |
| System font | 44.918 / 26,020 | 44.403 / 26,084 | 45.017 / 26,016 |
| Ahem SFNT | 39.345 / 26,004 | 38.673 / 25,944 | 38.171 / 25,884 |
| Ahem WOFF (current only) | — | — | 35.049 / 25,852 |

Unchanged first-list/system/SFNT times are **+2.8% / +0.2% / −3.0%** vs
base, with identical-base control **−3.0% / −1.1% / −1.7%**. These small
whole-process differences do not establish a speed gain. Corrected named
fallback is **+10.1%** on this workload, which now loads/uses three requested
fonts and paints different glyphs; it must not be sold as identical work.
No meaningful RSS change is claimed from these small-page measurements.
The structured key is larger than the former 64-bit key and private lists
are now retained for ordinary multi-family requests: those are real memory
costs, not eliminated by flat RSS here. The 4,096-glyph and eight-loaded-face
caps are unchanged; long-lived list-resolution storage remains unbounded
as documented in the follow-up.

Binary **16,336,112 → 16,336,928 bytes**, **+816 bytes** (~0.005%). No
production code changed after the measured implementation.
Generated binaries/dependencies/logs stay under ignored build paths. No
scoreboard expectations, floors, metrics or README suite count are changed.

## Still open

**Grapheme/variation-sequence fallback** and shaping-run coverage beyond
single-codepoint cmap matching remain open, as do asynchronous font loading,
negative caching, bounded list-resolution storage and the wider font cache
lifecycle. Single-unrestricted-family installed RTL fallback retains its
existing run heuristic. This is not all CSS Fonts matching, variable fonts,
WOFF2/CFF, stretch/small-caps/ligature controls or language-system shaping.
