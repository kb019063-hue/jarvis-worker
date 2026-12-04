# Phase 753: Devanagari extensions keep their shaping script

## What was wrong

The itemizer treated U+A8E0..A8FF and U+11B00..11B09 as Common instead of
Devanagari. A following Latin character then separated an extension from its
Devanagari base: named/installed whole-unit matching failed for marks, and a
selected font's Dev2-only features did not apply even to non-mark extensions.
This is the U+A8FF gap explicitly deferred in Phase 742, in ROADMAP Tier 1
fonts/shaping and task 656. Baseline is pristine main `fd483e2f`.

## What changed

`classify_codepoint_script` adds the two ranges to its existing Dev2 predicate.
Unicode 17 assigns all 42 characters there Script=Devanagari. The earlier
Inherited branch and all other script classifications are unchanged. No new
table, search, allocation, retained state, normalization or shaping algorithm
is introduced. Existing style/weight/range/member rules, installed search cap,
excluded continuations, 32-scalar bound and retained glyph owners still apply.
The Phase 742 historical U+A8FF negative now expects the whole face.

## Independent references and reproduction

The generator exhausts all Unicode scalars using Node 22.22.3's Unicode 17
Script=Devanagari property, cross-checks the positive inventory with fontTools
4.69.1, and records it in `753-devanagari-extension-oracle.json`. It generates
three deterministic fonts from the vendored public-domain/CC0 Ahem (source
SHA-256 is recorded in the manifest). Nominal faces have different sentinel
metrics; the feature font adds Dev2-only `ccmp` substitutions with observable
glyph/advance/ink changes, alongside `mark`/`mkmk` anchors. Fonts include cmap
coverage for excluded continuations so that a coverage miss cannot by itself
explain the negative exclusion tests.

HarfBuzz 12.1.0 (uharfbuzz 0.52.0) shapes explicitly selected font/script runs,
not CSS family matching. **83** expected contracts comprise **42** extension
feature witnesses, **38** named/installed contracts (all **19** extension marks
in each path), and **3** unchanged ordinary/Inherited/basic-Devanagari controls.
The focused suite compares glyph IDs, positions, advances, original UTF-8 byte
clusters and physical-face sentinels. It additionally checks policy, source
memoization, caps, owners after resets/eviction, supplementary byte boundaries,
nominal lookup, and CSS layout. It is not a real-font Indic shaping oracle.

```sh
python3 -m pip install --target build/753-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/753-python-deps python3 tests/font/753-make-devanagari-extension-fixtures.py
# On pristine main, preserve both production binary and configured host:
make -j2 all
cp build/litebird build/litebird-before-753
python3 tests/font/753-build-cli-fixture.py --output build/753-cli-before
python3 tests/font/753-check-devanagari-extension-render.py --binary build/753-cli-before
# Apply this phase, build and check:
make -j2 all
make suite SUITE=tests/suites/753-devanagari-extension-itemization.cpp
python3 tests/font/753-build-cli-fixture.py
python3 tests/font/753-check-devanagari-extension-render.py
# After pushing, run only this suite through the canonical sanitizer target:
make -j2 asan-suite SUITE=tests/suites/753-devanagari-extension-itemization.cpp
```

The configured CLI host changes no production option: it uses the existing
public fallback-path API and deterministic primary fonts, then invokes the
unmodified `src/main.cpp` entry point. The checker uses the independent PNG
reader to compare predicted solid ink extent and black area, not a second
engine rendering. Baseline focused suite fails check **16** on U+A8E0;
configured CLI improves **3/83 → 83/83**.

## Regression evidence

On implementation `bdbf84db` (documentation head `651001ff`), compared with
pristine main `fd483e2f`:

- Focused **3069 normal + 3069 canonical ASan/UBSan checks**, no report.
- Full plain **767/767 engine suites + 114 cross-origin checks**, all pass.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero unlisted. No floor or expectation ledger changed.
- parse5 differential: **6000** generated pages, zero corrected differences;
  XML: **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render **74/76 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict pristine-main/current comparisons across
  **76 + 41** pages have **zero changed RGBA pixels**, tolerance zero.
- Earlier font CLI 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
  693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734 **26/26**,
  742 **26/26**. New configured CLI 753 **3/83 → 83/83**.
- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations (mutation pool **3074**),
  **2400** media, **5009** colors; Brotli **53** valid / **49** cap / **6**
  invalid / **2000** mutations; network **57** curated + **150** mutations,
  all four planted faults caught. No findings.
- Independent font/manifest regeneration is byte-identical; Python compilation,
  document/suite shape, number checks and diff whitespace pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-753 AFTER=build/litebird`;
repeat the latter with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Integration rerun

Merged then-current main `34cf0289` cleanly as `9bb82db8`. On that combined
tree, canonical own-suite ASan/UBSan again passes **3069** checks, full plain
**769/769 engine suites + 114 cross-origin checks** pass, and all conformance,
parse5/XML differential, round-trip, render and Canvas gates above pass again
with the same scores. The rebuilt configured CLI again passes **83/83**. Isolated full fuzzing
also passes again with no findings.
The strict before/after pixels and cost table below remain explicitly scoped
to the earlier pristine-main `fd483e2f` / implementation `bdbf84db` pair;
they do not attribute unrelated Canvas/network integration changes to this fix.

A second clean integration of main `84162846` is `3c278d0f`. Final canonical
own-suite ASan/UBSan again passes **3069** checks; **770/770 engine suites +
114 cross-origin checks** pass. All listed conformance/differential/render
checks, rebuilt CLI **83/83**, and isolated full fuzzing pass again, with the
same scores/counts and no findings. No Devanagari implementation adjustment
was needed for either integration. This is the second local main refresh;
measurement evidence above/below retains its explicitly named older tree.

## Controlled costs

Run alone after fuzzing with implementation `bdbf84db`, the pinned fixtures and
`753-measure-devanagari-extension-cost.py --before build/753-cli-before --reps 31`.
Each page has 200 blocks; one warmup and **31** measured repetitions rotate
pristine-main configured host / identical copied host / current host. Native
child-process median wall milliseconds and current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 45.204 | 45.621 | 45.321 | 26128 |
| Ordinary | 46.778 | 45.623 | 45.626 | 25396 |
| Basic Devanagari | 43.219 | 43.045 | 42.151 | 25580 |
| Latin + Inherited | 41.415 | 41.426 | 41.532 | 25536 |
| Strong-script edge (changed work) | 42.838 | 42.845 | 42.666 | 25504 |
| Named extension mark (changed work) | 42.886 | 43.377 | 42.431 | 25636 |
| BMP feature (changed work) | 43.312 | 42.203 | 42.881 | 25540 |
| Supplementary feature (changed work) | 42.974 | 43.003 | 43.812 | 25540 |
| Installed extension (changed work) | 42.796 | 42.748 | 42.411 | 25640 |

The first four assert identical decoded pixels. Current medians vary about
**−2.5% to +0.3%** against main, with identical-copy drift up to **2.5%**.
**No speedup is claimed.** The last five assert changed pixels and are not
identical-work regression comparisons. In particular the strong-script-edge
page (`A` + U+A8FF + `X`) keeps the Latin starter's face but now has an actual
Dev2 script boundary; its paint must not be treated as an unchanged control.
The harness initially asserted equality there and correctly failed; the final
run explicitly records it as changed work, not a performance control.

Peak RSS stays about 25–26 MiB; no memory-saving claim. Production CLI size is
**16585688 → 16585688 bytes**; configured host **16599000 → 16599000 bytes**.
The classifier adds two range checks and no allocation or retained cache.
These native process/layout timings are observations, not performance floors.

## Still open

General Unicode script itemization/ScriptExtensions, Indic syllable/conjunct
shaping, full UAX #29 fallback, larger units, cross-member aggregation, general
shaping-support coverage beyond cmap, platform discovery and asynchronous
loading remain open. No claim of completing Devanagari shaping is made.
