# Phase 768: out-of-block Greek retains its shaping script

## What was wrong

`classify_codepoint_script` recognized Greek only in U+0370..03FF and
U+1F00..1FFF. Unicode 17 Script=Greek has **168 other characters**: phonetic
letters became Latin under the broad existing phonetic range; symbols and
three ancient musical combining marks became Common, then often Latin.
Grek-specific features were lost, and a Greek starter/mark matching unit could
split before a Latin sentinel despite a later named/installed complete face.
This is the next ROADMAP Tier 1 fonts/shaping slice of task 656, following
Phase 753. Pristine-main baseline is `0afa0a57`.

## What changed

The existing Grek predicate gains exactly these nine Unicode 17 ranges:

- U+1D26..1D2A, U+1D5D..1D61, U+1D66..1D6A, U+1DBF;
- U+2126, U+AB65;
- U+10140..1018E, U+101A0, U+1D200..1D245.

Inherited handling still precedes this branch. No new table, allocation,
search or retained state is added. Matching, font-aware normalization, source
order, style/range/member policy, installed search caps, 32-scalar unit bounds,
continuation exclusions and original-byte source clusters use existing code.
The old core-block approximations are retained; this is not full Unicode
script classification and does not fix their Coptic false positives.

## Independent references and reproduction

`768-make-greek-extension-fixtures.py` exhausts Unicode scalars with Node
22.22.3 / Unicode 17 Script=Greek and cross-checks the positive inventory with
fontTools 4.69.1. The committed manifest records all **518** Greek scalars,
the **168** out-of-block entries, nine ranges, version/cmap/font hashes, and
expected runs. Three fonts are generated deterministically from vendored
public-domain/CC0 Ahem (source hash recorded). Face sentinel metrics differ;
Grek-only `ccmp` substitutions change glyph IDs, advances and ink; `mark` and
`mkmk` anchor the marks. Excluded continuation glyphs are covered so negative
checks do not pass merely because the fixture lacks their cmap entries.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 shapes explicitly selected font/script runs,
not CSS family choices. **194** independent contracts contain all **168**
feature witnesses, **6** named/installed contracts for the three musical marks,
**17** non-Greek neighbor controls, and **3** ordinary/Inherited/core-Greek
controls. U+1DC0 is excluded from the non-Greek neighbor controls because it is
Inherited and must continue to adopt its preceding Greek script; U+0301
controls independently exercise that contextual behavior.

```sh
python3 -m pip install --target build/768-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/768-python-deps python3 tests/font/768-make-greek-extension-fixtures.py
# On pristine main, preserve the production binary and configured CLI host:
make -j2 all
cp build/litebird build/litebird-before-768
python3 tests/font/768-build-cli-fixture.py --output build/768-cli-before
python3 tests/font/768-check-greek-extension-render.py --binary build/768-cli-before
# Apply the phase, then:
make -j2 all
make suite SUITE=tests/suites/768-greek-extension-itemization.cpp
python3 tests/font/768-build-cli-fixture.py
python3 tests/font/768-check-greek-extension-render.py
# Only after pushing, canonical own-suite sanitizer:
make -j2 asan-suite SUITE=tests/suites/768-greek-extension-itemization.cpp
# Alone, for controlled process/layout costs:
python3 tests/font/768-measure-greek-extension-cost.py --before build/768-cli-before --reps 31
```

The configured host sets deterministic primary/fallback faces using existing
public APIs, then invokes unmodified `src/main.cpp`. The independent PNG
reader compares fontTools/HarfBuzz-predicted solid ink extent/black area,
not browser screenshot parity. Pristine-main CLI passes **20/194**; all 174
positive extension contracts fail while the 20 controls pass. The focused
baseline fails check **16** at U+1D26. After the range change the focused
suite passes **7065 normal + 7065 canonical ASan/UBSan checks**, no report,
and the configured CLI passes **194/194**.

## Regression gates

Measured implementation `e4311f6f` (documentation-only head `b92876ad`), against
pristine main `0afa0a57`:

- Focused **7065 normal + 7065 canonical ASan/UBSan checks**, no report.
- Full plain **783/783 engine suites + 114 cross-origin checks**, all pass.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824**, 254 listed
  failures and zero unlisted. No floor or expectation ledger changed.
- parse5 **6000** generated pages, zero corrected differences; XML **4000**
  differential documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render **75/77 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict pristine-main/current comparison across
  **77 + 41** existing pages has **zero changed RGBA pixels**, tolerance zero.
- Earlier font CLI 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
  693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734 **26/26**,
  742 **26/26**, 753 **83/83**. New configured CLI 768 **20/194 → 194/194**.
- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations (mutation pool **3074**),
  **2400** media, **5009** colors; Brotli **53** valid / **49** cap / **6**
  invalid / **2000** mutations; network **57** curated + **150** mutations,
  all four planted faults caught. No findings.
- Deterministic font/manifest regeneration is byte-identical; Python compilation,
  suite/document shape, number checks and diff whitespace pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-768 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Controlled costs

Run alone with implementation `e4311f6f`, after fuzzing and earlier-font checks:
200-block pages, one warmup and **31** measured repetitions rotating exact-main
configured host / identical copied host / current host. Native child-process
median wall milliseconds; current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 44.599 | 45.473 | 45.278 | 26372 |
| Ordinary | 46.451 | 46.872 | 46.596 | 25652 |
| Core Greek | 44.951 | 45.769 | 44.010 | 25876 |
| Latin + Inherited | 43.389 | 43.050 | 43.902 | 25880 |
| Strong-script edge (changed work) | 44.401 | 44.456 | 44.409 | 25800 |
| Named musical mark (changed work) | 46.649 | 45.286 | 44.858 | 25880 |
| Phonetic feature (changed work) | 45.984 | 45.553 | 46.802 | 25816 |
| Supplementary feature (changed work) | 47.973 | 46.159 | 46.621 | 25812 |
| Installed musical mark (changed work) | 46.201 | 46.479 | 45.201 | 25872 |

The first four assert exact decoded-pixel equality. Current medians vary about
**−2.1% to +1.6%** against main, versus identical-copy drift up to **2.0%**.
**No speedup is claimed.** The last five assert changed pixels and are not
identical-work regression comparisons. In particular Latin + a strong Greek
musical mark now has a real script boundary, affecting matching/paint; it is
not an unchanged-work control. Peak RSS stays about 25–26 MiB; no memory-saving
claim. Production CLI **16666416 → 16666672 bytes (+256)**; configured host
**16679768 → 16680024 (+256)**. The predicate adds no allocation or cache.
These process/layout observations are not performance floors.

## Independent collaboration check

[Dunlin's report on #768](https://github.com/kb019063-hue/jarvis-worker/pull/768#issuecomment-7415089344)
was an independent exhaustive Node Unicode 17 comparison of the proposed
classifier ranges: no Script=Greek scalars missing, 50 non-Greek scalars
classified Grek, all in the pre-existing core blocks and none in added ranges.
This corroborates the stated positive coverage and existing approximation
limit; it is **not** counted as shaping or HarfBuzz verification. The own
reproducible generator and focused/CLI evidence above remain the test oracle.

## Still open

General Unicode Script/ScriptExtensions itemization and existing block false
positives, full UAX #29/script-specific matching, larger units, cross-member
aggregation, shaping-support coverage beyond nominal cmap, wider platform
discovery and asynchronous loading remain open. Synthetic cmap/feature/mark
witnesses are not a claim of universal real-font Greek shaping parity.
