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
- Independent font/manifest regeneration is byte-identical; Python compilation,
  document/suite shape, number checks and diff whitespace pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-753 AFTER=build/litebird`;
repeat the latter with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Still open

General Unicode script itemization/ScriptExtensions, Indic syllable/conjunct
shaping, full UAX #29 fallback, larger units, cross-member aggregation, general
shaping-support coverage beyond cmap, platform discovery and asynchronous
loading remain open. No claim of completing Devanagari shaping is made.
