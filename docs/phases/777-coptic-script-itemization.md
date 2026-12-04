# Phase 777: Coptic retains its own shaping script

## What was wrong

The itemizer had no Coptic identity. U+03E2..03EF fell inside its broad Greek
block approximation; the other Coptic characters fell through Common and
usually resolved as Latin. `copt` OpenType features were never selected, and
Coptic starters in the old Greek block could split from Coptic marks during
whole-font matching. This is the Coptic false-positive gap explicitly left by
Phase 768, in ROADMAP Tier 1 fonts/shaping and task 656. Pristine main is
`cff89a38`.

## What changed

An internal `copt` tag and three exact Unicode 17 Script=Coptic ranges feed the
existing generic OpenType path, before the Greek approximation:
U+03E2..03EF, U+2C80..2CF3, U+2CF9..2CFF (**137 scalars**). Inherited handling
still runs first. Fourteen Coptic letters cease to select Greek plans; the
other **36** non-Greek false positives in the old Greek core approximation
remain open. Greek's positive repertoire and all unrelated script rules are
unchanged. No matching, normalization, loader, source/style/range/member,
search-cap, cache ownership or byte-cluster algorithm is changed. No new
allocation, retained cache, public API or external dependency is added.

## Independent references and reproduction

`777-make-coptic-script-fixtures.py` exhausts Node 22.22.3 / Unicode 17
Script=Coptic and cross-checks fontTools 4.69.1. Its manifest records the entire
137-scalar repertoire, exact three ranges, six non-Coptic neighbors, source and
generated font hashes, cmaps and versions. Three deterministic fonts derive
from vendored public-domain/CC0 Ahem. Nominal/whole-face sentinel metrics
identify physical faces; `copt`-only `ccmp` substitutions change glyph IDs,
advances and ink. `mark`/`mkmk` anchors cover original and substituted bases.
Coptic U+03E2 has a dedicated base substitution witness as it is both the
matching starter and a member of the exhaustive repertoire. Excluded
continuations have cmap coverage, so rejection cannot pass on a cmap miss alone.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 shapes explicitly selected font/script runs;
it does not choose CSS fallback. **153** independent contracts comprise
**137** Coptic feature witnesses, **6** named/installed matches (all three
Coptic marks), **6** non-Coptic boundary controls and **4** ordinary/Latin-
Inherited/Coptic-Inherited/Greek-Inherited cases. Greek and Latin share fixture
glyphs with Coptic, ensuring script-only substitutions cannot leak by glyph ID.
The focused suite checks exact glyph/advance/offset/font/original UTF-8 cluster
rows, matching policy, owners after resets/eviction, 2/3-byte boundaries, capped
installed search, excluded continuations, 32-scalar units and actual CSS layout.

```sh
python3 -m pip install --target build/777-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/777-python-deps python3 tests/font/777-make-coptic-script-fixtures.py
# Preserve these on pristine main before the source change:
make -j2 all
cp build/litebird build/litebird-before-777
python3 tests/font/777-build-cli-fixture.py --output build/777-cli-before
python3 tests/font/777-check-coptic-script-render.py --binary build/777-cli-before
# Apply this phase, then:
make -j2 all
make suite SUITE=tests/suites/777-coptic-script-itemization.cpp
python3 tests/font/777-build-cli-fixture.py
python3 tests/font/777-check-coptic-script-render.py
# After pushing, canonical own-suite sanitizer only:
make -j2 asan-suite SUITE=tests/suites/777-coptic-script-itemization.cpp
# Alone, after other checks finish:
python3 tests/font/777-measure-coptic-script-cost.py --before build/777-cli-before --reps 31
```

The configured host uses existing public APIs to set deterministic primary and
fallback fonts, then invokes unmodified `src/main.cpp`. The independent PNG
reader compares fontTools/HarfBuzz-predicted solid ink extent/black area, not
an engine screenshot as reference. Baseline focused suite fails check **7**
at U+03E2; configured CLI **9/153 → 153/153**. The focused suite passes
**5589 normal + 5589 canonical ASan/UBSan checks**, no report. All nine unchanged controls pass
before the fix; all Coptic features/matches and Coptic-Inherited fail before it.

## Regression gates

Implementation `36691e9e` (documentation head `e4589811`) against pristine
main `cff89a38`:

- Focused **5589 normal + 5589 canonical ASan/UBSan checks**, no report.
- Full plain **788/788 engine suites + 114 cross-origin checks**, all pass.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824**, 254 listed
  failures and zero unlisted. No floor or expectation ledger changed.
- parse5 **6000** generated pages, zero corrected differences; XML **4000**
  differential documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render **75/77 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict pristine-main/current comparison across
  **77 + 41** existing pages has **zero changed RGBA pixels**, tolerance zero.
- Font/manifest regeneration is byte-identical; Python compilation, suite and
  document shape, number checks and diff whitespace pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-777 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Still open

General Script/ScriptExtensions itemization, the remaining legacy Greek block
false positives, full UAX #29/script-specific fallback, larger/cross-member
units, wider discovery/loading and real-font shaping parity remain open. This
is a Coptic identity fix in the existing generic shaper, not a universal
Coptic-font conformance claim.
