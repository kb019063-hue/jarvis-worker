# Phase 652 — independent WOFF 1 fixtures

`652-ahem.woff` is fontTools 4.69.1's WOFF 1 packaging of the existing
`tests/wpt/fonts/Ahem.ttf` (11 tables), with compressed XML metadata and an
opaque private block. `652-ahem-decoded.ttf` is its independent fontTools
reconstruction (byte-identical to that original TTF). `652-ahem-raw.woff`
stores the same tables uncompressed. Both are read back by fontTools with
checksum verification during generation. `652-woff-oracle.json` records
versions, sizes and SHA-256 hashes. No engine code generates the expectations.

Regenerate from the repository root:

```sh
python3 -m pip install --target build/652-python-deps fonttools==4.69.1
PYTHONPATH=build/652-python-deps python3 tests/font/652-make-woff-fixtures.py
```

The original Ahem name table states:

> The Ahem font belongs to the public domain. In jurisdictions that do not
> recognize public domain ownership of these files, the following Creative
> Commons Zero declaration applies:
> http://labs.creativecommons.org/licenses/zero-waive/1.0/us/legalcode

Ahem's `X` advance is exactly one em. Tests compare full reconstructed bytes,
metrics and glyph coverage, then font selection/layout through CSS data URLs.
The malformed-container assertions follow WOFF 1.0, pinned W3C source commit
`c509acda9b5e4b976b1f07d268c47b67e1430047` (`woff1/spec/Overview.html`).
WOFF2 and CFF outlines are not added by Phase 652.

## Independent W3C corpus and real CLI rendering

```sh
c++ -std=c++20 -O2 -Iinclude tests/font/652-woff-probe.cpp \
    src/render/WoffDecoder.cpp src/net/Deflate.cpp -o build/652-woff-probe
python3 tests/font/652-check-w3c-woff.py --decoder build/652-woff-probe
python3 tests/font/652-check-woff-render.py --binary build/litebird
# Run alone, with the saved base binary and a copy-of-base timing control:
python3 tests/font/652-measure-font-cost.py --before build/litebird-before-652
```

The W3C checker downloads the pinned `w3c/woff` source archive into ignored
`build/`, derives acceptance/refusal from the upstream UA test pages' P/F
glyphs, and checks **291/291** decisions. It checks container decoding even
for CFF fixtures, **not** CFF outlines or optional metadata display. Upstream
fonts/pages are not republished in this repository.

The real CLI rendering check reads PNGs independently and compares compressed
and raw CSS WOFF sources with the fontTools SFNT. Four 20px Ahem X must span
80 pixels and fill 1,600 black pixels; full RGBA parity is required. The saved
base must fail that check. The cost script alternates base, an identical copy
of base, and current binary, with one warmup then eleven repetitions per
workload, retaining logs/artifacts only in `build/`. It compiles the tiny
`652-measure-process.c` helper for a native monotonic clock and per-engine
`wait4` peak RSS; this avoids inheriting Python's PNG-buffer memory as an RSS
floor and does not require GNU time. These are not external browser
screenshot comparisons.

## Phase 656 — independent unicode-range face-selection fixtures

`656-make-range-fixtures.py` uses fontTools **4.69.1** to derive three fonts
from the same public-domain/CC0 Ahem source described above. At 20px their
advances are **20px** (`656-narrow.ttf`), **40px** (`656-wide.ttf`) and **60px**
(`656-missing.ttf`); the last font's cmap has **no X**. Their solid square
outlines are unchanged. Hebrew Alef/Bet are mapped to the X/Y glyphs for RTL
range-selection tests. `656-range-oracle.json` records independent readback
metrics/cmap, sizes and hashes. Timestamp recalculation is disabled and
repeated generation is byte-identical.

```sh
python3 -m pip install --target build/656-python-deps fonttools==4.69.1
PYTHONPATH=build/656-python-deps python3 tests/font/656-make-range-fixtures.py
make suite SUITE=tests/suites/656-unicode-range-webfonts.cpp
python3 tests/font/656-check-range-render.py --binary build/litebird
```

The real CLI checker is **1/8 on the saved base → 8/8 after**. It independently
reads PNG pixels, measuring the ink extent and 1,200 black pixels of three
20px Ahem glyphs. Three glyphs are intentional: with only two, an incorrect
second advance would not move visible ink. Single/wildcard/interval ranges,
overlap order, cmap holes, no-match, descriptor precedence and next-family
fallback are covered. No external browser screenshot parity is claimed.
CSS Fonts 4 and pinned upstream WPT cases supply the matching contract;
see [Phase 656](../../docs/phases/656-unicode-range-webfonts.md).

## Phase 661 — the next named family before installed fallback

`661-make-list-fixtures.py` uses fontTools **4.69.1** and the same Ahem
public-domain/CC0 source notice above. First covers space/X/Hebrew Alef/U+1F600
with **20px** advances at 20px. Second covers space/Y/Hebrew Bet with **40px**
advances. Third covers space/XYZ/both Hebrew letters with **60px** advances.
All glyph outlines remain Ahem's solid square (20 × 20 at 20px). The format 4
and 12 cmaps and both legacy/typographic family names are independently
written/read back; `661-list-oracle.json` records metrics, names, sizes and
hashes. Generation is byte-identical with timestamp recalculation disabled.

```sh
python3 -m pip install --target build/661-python-deps fonttools==4.69.1
PYTHONPATH=build/661-python-deps python3 tests/font/661-make-list-fixtures.py
make suite SUITE=tests/suites/661-font-family-list-fallback.cpp
python3 tests/font/661-check-list-render.py --binary build/litebird
# Run alone: native-clock/wait4 base + identical-base control + current:
python3 tests/font/661-measure-list-cost.py --before build/litebird-before-661
```

The real CLI checker improves **1/12 → 12/12**, requiring independently
known ink extent and 1,200 black pixels for three Ahem glyphs, not merely
matching two paths through the engine. It includes full lists with no subset
descriptors, failures/duplicates/quoted commas, style isolation, supplementary
characters, RTL lists and a positive control. No external-browser screenshot
comparison is claimed. The standalone suite's explicit cache-alias controls
use actual family IDs 8,192 apart and two live fonts 1 MiB apart. It fully
restores the singleton and does not load thousands of font files. The cost
harness requires exact pixels for an unchanged-first-face workload; its
fallback workload intentionally changes output and is labelled accordingly.
[Phase 661](../../docs/phases/661-the-next-named-font-is-a-fallback.md) records
full gates, measured costs and the still-open cluster/variation limitations.

## Phase 669 — failed loading has a registration lifetime

Reuses the fontTools 661 fixtures above; no new fonts or expected glyph
metrics are generated by the engine.

```sh
make suite SUITE=tests/suites/669-failed-webfonts-are-not-retried.cpp
python3 tests/font/669-check-failed-font-loading.py --binary build/litebird
# Run alone, after saving the base binary:
python3 tests/font/669-measure-failed-font-cost.py --before build/litebird-before-669
```

The real CLI checker serves a private loopback HTTP fixture with `no-store`
responses, so HTTP caching cannot mask repeated font-source requests. It
checks exact request counts, ordered 404/invalid/success fallback, a new
process/document recovering under the same URLs, and independently known
ink extents/1,200 black pixels. A failed registration must not restart its
source list for later characters. This is not an external-browser oracle;
the contract is pinned CSS Fonts / Font Loading state and source order.

The standalone suite checks callbacks across metrics/shaping/rasterization,
same-family new registrations, ranges/styles/composites, the failed ninth
load at a full positive cache, genuine eviction and clear/re-register loops.
It restores the singleton. The controlled cost harness uses the existing
native monotonic-clock/`wait4` helper with base/copy/current rotation and
requires exact pixel parity in all four workloads. It measures whole-process
startup/layout/PNG output with data URLs, not network latency. See
[Phase 669](../../docs/phases/669-failed-webfonts-are-not-retried.md) for
measured results and the remaining asynchronous/successful-eviction gaps.

## Phase 684 — cmap14 variation glyphs within a selected face

`684-make-variation-fixture.py` reuses the public-domain/CC0 Ahem above with
fontTools **4.69.1**, writing/read-checking format 4/12 ordinary cmaps and a
format 14 UVS table. Ordinary glyph advances are 20px; the two variants are
40px/60px at 20px, with unchanged solid 20px-square outlines. It also runs
**uharfbuzz 0.52.0 (HarfBuzz 12.1.0)** and records exact six-field glyph /
advance / offset / cluster rows, mappings and hashes in
`684-variation-oracle.json`. Repeated generation is byte-identical.

```sh
python3 -m pip install --target build/684-python-deps fonttools==4.69.1 uharfbuzz==0.52.0
PYTHONPATH=build/684-python-deps python3 tests/font/684-make-variation-fixture.py
make all
# Work around the existing shaping-probe target's omitted WOFF dependencies:
g++ -std=c++20 -O2 -Iinclude tools/shaping/probe.cpp \
  build/render/FontRenderer.o build/js/StringUnicodeTables.o \
  build/render/WoffDecoder.o build/net/Deflate.o -o build/shaping-probe
PYTHONPATH=build/684-python-deps python3 tests/font/684-check-variation-shaping.py --live-harfbuzz
python3 tests/font/684-check-variation-render.py --binary build/litebird
make suite SUITE=tests/suites/684-cmap14-variation-glyphs.cpp
# Alone, with a saved base and identical-base-copy control:
python3 tests/font/684-measure-variation-cost.py --before build/litebird-before-684
```

The six-field differential improves **5/15 → 15/15**; independent real CLI
known ink/area improves **4/11 → 11/11**. Both include positive/negative
selector controls, supplementary base/selectors, normalization and RTL. No
external-browser screenshot parity is claimed. The standalone suite also
checks malformed optional tables while adjacent SFNT bytes remain present,
reload reset, no independent selector-subset fetch, UTF-8 byte clusters and
actual CSS layout. It restores the singleton. The cost harness labels the
intentional variant-output change separately; other workloads require exact
RGBA parity. See [Phase 684](../../docs/phases/684-cmap14-variation-glyph-selection.md).
Cross-family variation/grapheme matching and broader script/emoji policy
remain open; this is within-selected-face glyph selection, not that fallback.

## Phase 686: named-family variation sequence matching

`686-{plain,variant,default}.ttf` are derivatives of the same public-domain /
CC0 Ahem source attributed above. `686-make-sequence-fixtures.py` regenerates
all three and `686-sequence-oracle.json` using fontTools 4.69.1 and uharfbuzz
0.52.0 / HarfBuzz 12.1.0 (`pip install --target build/686-python-deps ...`;
run with `PYTHONPATH=build/686-python-deps`). Hashes, versions, read-back UVS
coverage, per-face sentinel advances and exact expected-run shaping are
committed. Expected family choices are explicit CSS matching contracts;
HarfBuzz only shapes each chosen run, not browser font-family fallback.
`686-check-sequence-render.py --binary build/litebird` checks independent known
square-ink extents and areas through the real HTML/CSS/PNG CLI (14 cases).
`686-measure-sequence-cost.py --before BASE --after build/litebird` measures
isolated native process time/RSS with a rotating identical-base control.
Only FE0E/FE0F change family selection; other selectors stay in their chosen
face. Installed-font sequence discovery and general grapheme matching remain
open. See [Phase 686](../../docs/phases/686-named-variation-sequence-matching.md).

## Phase 693: installed variation sequence fallback

`693-second.ttf` is another derivative of the public-domain/CC0 Ahem source
attributed above, generated from `686-default.ttf`. Its disjoint PUA sequence
and 4em advance exercise loading a second installed face during one string.
`693-make-installed-oracle.py` uses fontTools 4.69.1 and uharfbuzz 0.52.0 /
HarfBuzz 12.1.0 to read back coverage/metrics and shape explicitly expected
runs, not to implement CSS fallback. It also reuses the three 686 fixtures;
all file hashes are in `693-installed-oracle.json`.

After `make all`, run `python3 tests/font/693-build-cli-fixture.py`, then
`python3 tests/font/693-check-installed-render.py`. The test host configures
the existing public fallback-path API and invokes the unmodified application
entry point (its symbol renamed at compile time). It neither modifies system
fonts nor adds a production test-only switch. Fourteen known-ink/area cases
exercise real HTML/CSS/layout/paint/PNG output, not browser screenshot parity.
`693-measure-installed-cost.py --before build/693-cli-before --after build/693-cli`
measures isolated native base/copy/current time and RSS; preserve the before
fixture host before modifying engine objects. Canonical own sanitizer tests
live in `tests/suites/693-installed-variation-sequences.cpp`. See
[Phase 693](../../docs/phases/693-installed-variation-sequence-fallback.md).

## Phase 707: named combining-pair matching

`707-{base,whole,composite}.ttf` derive from the public-domain/CC0 Ahem
attributed above. `707-make-combining-fixtures.py` uses fontTools 4.69.1,
Python Unicode 14.0.0 NFC and uharfbuzz 0.52.0 / HarfBuzz 12.1.0 to record
actual cmap/metrics, hashes, versions and exact glyph/advance/offset/cluster
rows in `707-combining-oracle.json`. Expected CSS runs are explicitly chosen;
HarfBuzz shapes the runs, not font-family fallback. Regeneration is byte-identical.
Whole-pair fonts include a 4px zero-advance mark with GPOS attachment, while
composite-only fonts omit nominal base/mark mappings. Sentinel advances of
20/40/60px identify the selected physical face independently of glyph IDs.

```sh
python3 -m pip install --target build/707-python-deps fonttools==4.69.1 uharfbuzz==0.52.0
PYTHONPATH=build/707-python-deps python3 tests/font/707-make-combining-fixtures.py
make -j2 all
make suite SUITE=tests/suites/707-named-combining-pairs.cpp
python3 tests/font/707-check-combining-render.py --binary build/litebird
# Alone, with a saved baseline:
python3 tests/font/707-measure-combining-cost.py --before build/litebird-before-707 --reps 31
```

The real CLI checks absolute ink extents/area with padding for raised marks,
not browser screenshot parity: **3/14 → 14/14**. It includes Greek/Hebrew,
supplementary base/mark and Å + acute → Ǻ. This is only isolated named base +
one nonzero-CCC mark matching with direct canonical composition, not full NFC,
UAX #29 segmentation or installed whole-cluster fallback. See
[Phase 707](../../docs/phases/707-named-combining-pair-matching.md).

## Phase 718: installed isolated combining-pair fallback

`718-second.ttf` derives from the public-domain/CC0 Ahem source attributed
above via `707-whole.ttf`; the other three 707 fixtures are reused unchanged.
Its disjoint PUA base + acute and 4em sentinel/advance exercise two installed
faces loaded during one string. `718-make-installed-pair-oracle.py` uses
fontTools 4.69.1, Python Unicode 14.0.0 NFC and uharfbuzz 0.52.0 / HarfBuzz
12.1.0, reads back cmap/metrics and records hashes, versions and exact expected
run glyph/advance/offset/byte-cluster rows. Face decisions are explicit policy
contracts, not HarfBuzz CSS matching. Repeated generation is byte-identical.

```sh
python3 -m pip install --target build/718-python-deps fonttools==4.69.1 uharfbuzz==0.52.0
PYTHONPATH=build/718-python-deps python3 tests/font/718-make-installed-pair-oracle.py
make -j2 all
make suite SUITE=tests/suites/718-installed-combining-pairs.cpp
python3 tests/font/718-build-cli-fixture.py
python3 tests/font/718-check-installed-pair-render.py
# Alone; save the baseline fixture host before changing engine objects:
python3 tests/font/718-measure-installed-pair-cost.py --before build/718-cli-before --reps 31
```

The CLI fixture configures existing primary objects with the base-only font
and uses public `set_fallbacks`, then invokes the unmodified real application
entry point (symbol renamed). No system font installation or production
test switch is needed. Known square ink/black area include raised GPOS marks;
this is not browser screenshot parity or proof of default OS discovery.
Configured CLI improves **4/15 → 15/15**; the explicit base/trap list avoids
conflating the legacy single-family RTL continuation heuristic. Larger
clusters and full normalization remain open. See
[Phase 718](../../docs/phases/718-installed-combining-pair-fallback.md).

## Phase 721: canonical single-NFC font-pair equivalence

`721-{base,composite,literal}.ttf` derive from the public-domain/CC0 Ahem
attributed above (`literal` via `707-whole.ttf`). The generator uses fontTools
4.69.1, Python Unicode 14.0.0 NFD/NFC and uharfbuzz 0.52.0 / HarfBuzz 12.1.0.
It records actual cmap/metrics, hashes, versions, **1165 enumerated canonical
pair spellings** and **20** named/installed expected-run cases. The inventory
is generated from independent Python Unicode decompositions, singleton aliases
and reordering candidates, not the engine's tables; it is not claimed to
exhaust Unicode 17 matching units. Regeneration is byte-identical.

For CSS's canonical-equivalent branch, Python computes the single NFC scalar
and HarfBuzz shapes that scalar, with clusters mapped back to original bytes.
HarfBuzz does not implement CSS fallback; its font-aware normalization on the
original unsupported aliases may retain .notdef glyphs instead. The literal
fixture contains the original alias mark but not its canonical combining mark:
unrestricted matching must preserve its two glyphs, while a composite-only
unicode-range must use the supported NFC glyph. Known square ink/area, a
positioned mark and 20/40/60px sentinels provide independent witnesses.

```sh
python3 -m pip install --target build/721-python-deps fonttools==4.69.1 uharfbuzz==0.52.0
PYTHONPATH=build/721-python-deps python3 tests/font/721-make-normalized-pair-oracle.py
make -j2 all
make suite SUITE=tests/suites/721-normalized-font-pairs.cpp
python3 tests/font/721-build-cli-fixture.py
python3 tests/font/721-check-normalized-pair-render.py
# Alone, with a configured baseline host saved before engine edits:
python3 tests/font/721-measure-normalized-pair-cost.py --before build/721-cli-before --reps 31
```

The configured host invokes the unmodified real CLI entry point, with existing
public primary/fallback objects set to fixtures; no system font installation
or production test switch. Configured CLI **7/20 → 20/20**, not browser
screenshot parity or default OS discovery. Larger matching units, full UAX #29
and wider shaping/loading policy remain open. See
[Phase 721](../../docs/phases/721-canonical-nfc-font-pairs.md).


## Phase 734: isolated multiple combining marks

`734-make-multimark-fixtures.py` deterministically builds Ahem-derived
`734-{base,partial,whole,composite}.ttf` and `734-multimark-oracle.json` with
fontTools 4.69.1 / Python Unicode 14.0.0 / uharfbuzz 0.52.0 (HB 12.1.0).
The source Ahem remains public-domain/CC0 as attributed above. The manifest
records source/font hashes, cmap, versions, 583 independently enumerated
canonical multi-mark spellings and 26 explicit CSS face contracts shaped by
HarfBuzz. Chosen literal runs retain GPOS mark stacking; canonical-only matches
shape independently normalized single scalars. HarfBuzz is not a CSS matcher.
Inventory tests range-gate each expected NFC scalar to distinguish wrong
normalization despite shared outlines.

```sh
PYTHONPATH=build/734-python-deps python3 tests/font/734-make-multimark-fixtures.py
make suite SUITE=tests/suites/734-multimark-font-fallback.cpp
python3 tests/font/734-build-cli-fixture.py
python3 tests/font/734-check-multimark-render.py
# After pushing; canonical own-suite sanitizer only:
make -j2 asan-suite SUITE=tests/suites/734-multimark-font-fallback.cpp
# Run alone, with a pristine-main configured host preserved first:
python3 tests/font/734-measure-multimark-cost.py --before build/734-cli-before --reps 31
```

The configured host invokes the unmodified CLI entry point with deterministic
primary/fallback fixtures through public APIs. It is not default host discovery.
Configured CLI **2/26 → 26/26**, focused suite **4019 checks**.
CLI ink extent/solid area expectations come from fontTools rectangles plus HB
positions, read back by the independent PNG reader, not browser screenshot
parity. Scope is 1–31 nonzero-CCC marks after a starter in one itemized script,
not complete UAX #29 or cross-member aggregation. See
[Phase 734](../../docs/phases/734-isolated-multimark-font-fallback.md).


## Phase 742: ordinary marks with CCC zero

`742-make-zero-ccc-fixtures.py` generates Ahem-derived
`742-{base,partial,whole}.ttf` and `742-zero-ccc-oracle.json` with pinned
fontTools 4.69.1 / Python Unicode 14.0.0 / uharfbuzz 0.52.0 (HB 12.1.0),
using Node v22.22.3's Unicode 17 default-ignorable property. The source Ahem is
public-domain/CC0 as attributed above. The manifest records hashes, cmap,
versions and **141** ordinary CCC-zero marks from representative scripts.
Inventory checks prove named/installed face selection and nonmissing glyphs,
not general script shaping parity. **26** explicit HarfBuzz expected runs
check glyph/advance/offset/cluster rows, including spacing Mc advances.
The configured CLI host invokes the unmodified entry point through existing
public objects with deterministic primary/fallback fonts; the independent PNG
reader compares fontTools/HB-predicted solid area and ink, not another browser.

```sh
PYTHONPATH=build/742-python-deps python3 tests/font/742-make-zero-ccc-fixtures.py
make suite SUITE=tests/suites/742-zero-ccc-font-fallback.cpp
python3 tests/font/742-build-cli-fixture.py
python3 tests/font/742-check-zero-ccc-render.py
# After pushing, canonical own-suite sanitizer:
make -j2 asan-suite SUITE=tests/suites/742-zero-ccc-font-fallback.cpp
# Alone, with a pristine-main configured host saved before engine edits:
python3 tests/font/742-measure-zero-ccc-cost.py --before build/742-cli-before --reps 31
```

Focused **3909 normal/ASan checks** pass; configured CLI **2/26 → 26/26**.
Default ignorables, selectors, joins, halfwidth modifiers and emoji modifiers
remain outside this slice. The 32-input-scalar bound, representation-specific
ranges and no-prefix boundary behavior remain. See
[Phase 742](../../docs/phases/742-ccc-zero-marks-in-font-fallback.md).

## Phase 753: Devanagari extension script identity

`753-make-devanagari-extension-fixtures.py` generates Ahem-derived
`753-{base,whole,features}.ttf` and `753-devanagari-extension-oracle.json`.
The public-domain/CC0 source is attributed above; the manifest records its
hash, all generated hashes, cmaps and versions. Node 22.22.3 / Unicode 17
exhaustively inventories Script=Devanagari, cross-checked with fontTools 4.69.1.
All **42** out-of-basic-block characters (U+A8E0..A8FF, U+11B00..11B09)
have Dev2-only feature witnesses. The **19** extension marks each have named
and configured-installed matching contracts. With three controls, there are
**83** independent HarfBuzz 12.1.0 / uharfbuzz 0.52.0 expected runs.

```sh
PYTHONPATH=build/753-python-deps python3 tests/font/753-make-devanagari-extension-fixtures.py
make suite SUITE=tests/suites/753-devanagari-extension-itemization.cpp
python3 tests/font/753-build-cli-fixture.py
python3 tests/font/753-check-devanagari-extension-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/753-devanagari-extension-itemization.cpp
# Alone, with a pristine-main configured host saved before engine edits:
python3 tests/font/753-measure-devanagari-extension-cost.py --before build/753-cli-before --reps 31
```

The host configures existing public APIs then runs the unmodified CLI entry
point. Independent predicted solid ink area/extent improves **3/83 → 83/83**.
The suite checks exact glyph, position, advance, byte-cluster and face rows,
plus matching/lifetime/layout policy. This resolves Phase 742's deferred
U+A8FF case, not general script itemization, ScriptExtensions, Indic syllables
or universal real-font shaping parity. See
[Phase 753](../../docs/phases/753-devanagari-extension-itemization.md).

## Phase 768: Greek outside its core blocks

`768-make-greek-extension-fixtures.py` exhausts Node 22.22.3 / Unicode 17
Script=Greek (518 scalars, 168 outside U+0370..03FF and U+1F00..1FFF), with
fontTools 4.69.1 script cross-checks. It generates three public-domain/CC0
Ahem-derived `768-{base,whole,features}.ttf` fonts and
`768-greek-extension-oracle.json`; source/generated hashes, cmaps, versions,
nine extension ranges and 17 non-Greek neighbors are recorded. The feature
font's Grek-only substitutions distinguish script identity from cmap coverage.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 predicts 194 exact contracts: 168 extension
features, named/installed matching for each of three musical marks, 17 neighbor
controls and three ordinary/Inherited/core-Greek controls. The configured host
runs the unmodified CLI entry point using public font configuration; predicted
solid ink extent and area are read back independently. CLI **20/194 → 194/194**.

```sh
PYTHONPATH=build/768-python-deps python3 tests/font/768-make-greek-extension-fixtures.py
make suite SUITE=tests/suites/768-greek-extension-itemization.cpp
python3 tests/font/768-build-cli-fixture.py
python3 tests/font/768-check-greek-extension-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/768-greek-extension-itemization.cpp
# Alone, using the configured pristine-main host saved before engine edits:
python3 tests/font/768-measure-greek-extension-cost.py --before build/768-cli-before --reps 31
```

General Unicode Script/ScriptExtensions, pre-existing Coptic false positives
in the core Greek block, larger/cross-member matching and platform discovery
remain open. These synthetic witnesses are not universal real-font parity.
See [Phase 768](../../docs/phases/768-greek-out-of-block-itemization.md).

## Phase 777: Coptic owns its script

`777-make-coptic-script-fixtures.py` exhausts Unicode 17 Script=Coptic with
Node 22.22.3 and cross-checks fontTools 4.69.1: **137** scalars in three exact
ranges, including fourteen in the old Greek block. It generates Ahem-derived
`777-{base,whole,features}.ttf` (public-domain/CC0 source as attributed above)
and `777-coptic-script-oracle.json`. The manifest records source/generated
hashes, versions, cmaps, all scalars, ranges and six non-Coptic neighbors.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 predicts **153** exact runs: all137
Coptic-only feature witnesses, all three mark named/installed matches, six
boundary controls and four ordinary/Inherited-script cases. Script-only
substitutions, face sentinels and original/substituted mark anchors distinguish
script and physical-face selection from cmap coverage. Greek/Latin controls
share nominal glyphs with Coptic and must not acquire its feature plan.

```sh
PYTHONPATH=build/777-python-deps python3 tests/font/777-make-coptic-script-fixtures.py
make suite SUITE=tests/suites/777-coptic-script-itemization.cpp
python3 tests/font/777-build-cli-fixture.py
python3 tests/font/777-check-coptic-script-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/777-coptic-script-itemization.cpp
# Alone, with the pristine-main configured host saved before source edits:
python3 tests/font/777-measure-coptic-script-cost.py --before build/777-cli-before --reps 31
```

The configured real CLI uses existing public APIs then the unmodified entry
point. Independent predicted solid ink/area improves **9/153 → 153/153**.
This resolves fourteen Coptic false positives left by Phase 768, not its other
36 core-block false positives, general Script/ScriptExtensions, cross-member
fallback or real-font parity. See
[Phase 777](../../docs/phases/777-coptic-script-itemization.md).

## Phase 788: Greek core membership is not script identity

`788-make-greek-core-fixtures.py` independently enumerates Unicode 17 Greek
using Node and fontTools: all **518** Greek characters and **36** remaining
non-Greek/non-Coptic core scalars (4 Common + 32 unassigned). Three Ahem-derived
fonts (public-domain/CC0 source attributed above) supply Greek-only `ccmp`,
mark anchors, physical-face sentinel advances and fixed solid ink.
`788-greek-core-oracle.json` records versions, hashes, cmaps and **672**
HarfBuzz expected runs: 518 positives, 6 named/installed Greek-mark matches,
36 negatives in four contexts each, and 4 ordinary/Inherited controls.

```sh
PYTHONPATH=build/788-python-deps python3 tests/font/788-make-greek-core-fixtures.py
make suite SUITE=tests/suites/788-greek-core-itemization.cpp
python3 tests/font/788-build-cli-fixture.py
python3 tests/font/788-check-greek-core-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/788-greek-core-itemization.cpp
# Run alone with preserved pristine-main configured host:
python3 tests/font/788-measure-greek-core-cost.py --before build/788-cli-before --reps 31
```

The host invokes unmodified `src/main.cpp`; PNG ink/area is independently
predicted, not copied from the engine. Baseline **564/672**, focused baseline
fails check **18880** at `latin-374`, corrected suite **24262 normal + 24262 canonical ASan/UBSan checks**, no
report; CLI **672/672**.
This completes the 36 core false positives left by Phase 777; full
Script/ScriptExtensions, wider matching/loading and real-font parity remain
open. See [Phase 788](../../docs/phases/788-greek-core-script-identity.md).

## Phase 796: Cyrillic identity spans every script range

`796-make-cyrillic-script-fixtures.py` independently enumerates all **508**
Unicode 17 Script=Cyrillic scalars with Node and cross-checks fontTools. The
three Ahem-derived fonts (public-domain/CC0 source attributed above) supply
Cyrillic-only `ccmp`, mark/mkmk anchors and physical-face sentinel metrics.
`796-cyrillic-script-oracle.json` records versions, hashes, full cmaps,
10 positive ranges, 20 non-Cyrillic neighbors and **732** HarfBuzz contracts:
508 feature witnesses, 56 Latin/strong-mark edges, 112 named/installed matches
for all 56 Cyrillic marks, 32 actual-Inherited context checks and 4 controls.

```sh
PYTHONPATH=build/796-python-deps python3 tests/font/796-make-cyrillic-script-fixtures.py
make suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
python3 tests/font/796-build-cli-fixture.py
python3 tests/font/796-check-cyrillic-script-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
# Run alone with preserved pristine-main configured host:
python3 tests/font/796-measure-cyrillic-script-cost.py --before build/796-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp`; expected PNG ink/area
is predicted independently, not copied from an engine rendering. Baseline
**651/732**; native baseline fails check **11428** at U+1C80, corrected normal
suite **26433 normal + 26433 canonical ASan/UBSan checks**, no report, CLI
**732/732**. Final integrated 802-suite gates, fourteen earlier font CLI
checks, strict 119-page RGBA comparison, fuzzing and isolated cost measurements
pass. General ScriptExtensions,
wider matching/loading and real-font parity remain open. See
[Phase 796](../../docs/phases/796-cyrillic-script-identity.md).

## Phase 801 — independent WOFF 2 fixtures

`801-make-woff2-fixtures.py` builds the corpus with **fontTools 4.69.1**
compressions of the W3C test suite's reference TrueType fonts
(`SFNT-TTF.ttf`, `SFNT-TTF-Composite.ttf`, fetched from `w3c/woff2-tests`
into ignored `build/` when absent) plus hand-packed edge fixtures (all
three 255UInt16 encodings at 506 points, long loca, explicit bounding
boxes, hmtx transform flags 2 and 3, `loca`-before-`glyf`, and twenty-odd
refusal shapes). Every accept fixture's golden is the
`801-woff2-oracle.py` reconstruction and is cross-checked byte-for-byte
against the reference decoder of the specification's editors before it is
written; a fixture the two do not agree on is a generation failure, not a
golden (the one recorded divergence is the reference's wrong `loca`
directory offset for `loca`-first input). `801-woff2-oracle.json` records
expectations, golden names and the `#conform-*` rule of each refusal.

```sh
pip install --break-system-packages fonttools==4.69.1 brotli
python3 tests/font/801-make-woff2-fixtures.py
g++ -std=c++20 -O2 -Wall -Iinclude tests/font/801-woff2-probe.cpp \
    src/render/Woff2Decoder.cpp src/net/Brotli.cpp src/net/BrotliTables.cpp \
    -o build/801-woff2-probe
python3 tests/font/801-check-woff2-oracle.py --decoder build/801-woff2-probe
```

The checker grades the fixtures (36 agree) and then the W3C's own compiled
Format corpus (`w3c/woff2-compiled-tests`, downloaded to ignored `build/`
when absent) against the `testcaseindex.xht` validity contract: **193
agree, 103 out of scope, 0 mismatched** out of 296 cases. The out-of-scope
set is the never-inflated metadata stream's content rules, counted as
scope, never as agreement. See [Phase 801](../../docs/phases/801-woff2-webfonts.md).

## Phase 807: Georgian identity excludes block holes and Common U+10FB

`807-make-georgian-script-fixtures.py` independently enumerates all **173**
Unicode 17 Georgian scalars with Node/fontTools and all **19** non-Georgian
values in the old block spans (1 Common + 18 unassigned). Three Ahem-derived
fonts (public-domain/CC0 source attributed above) supply Georgian-only `ccmp`,
mark/mkmk anchors and physical-face sentinel advances. The manifest records
versions, hashes, cmaps, ranges, inventory and **255** HarfBuzz contracts:
173 positives, every negative in four contexts, four ordinary/Inherited
controls and two named/installed Inherited-mark matches.

```sh
PYTHONPATH=build/807-python-deps python3 tests/font/807-make-georgian-script-fixtures.py
make suite SUITE=tests/suites/807-georgian-script-itemization.cpp
python3 tests/font/807-build-cli-fixture.py
python3 tests/font/807-check-georgian-script-render.py
# After pushing:
make -j2 asan-suite SUITE=tests/suites/807-georgian-script-itemization.cpp
# Alone with a preserved pristine-main configured host:
python3 tests/font/807-measure-georgian-script-cost.py --before build/807-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp`; independently known
PNG ink/area is not copied from an engine rendering. Baseline **198/255**,
native baseline check **6244** at U+10C6; corrected **9261 normal + 9261
canonical ASan/UBSan checks**, no report, and CLI **255/255**.
Full 809-suite regressions, fifteen earlier font CLI checks, strict 119-page
RGBA comparison, fuzzing and isolated costs pass. General ScriptExtensions,
wider matching/loading, WOFF2 and real-font parity are not part of this Georgian slice. See
[Phase 807](../../docs/phases/807-georgian-script-identity.md).

## Phase 821: Armenian identity excludes five unassigned block holes

`821-make-armenian-script-fixtures.py` exhausts all **96** Unicode 17 Armenian
scalars and the five unassigned values in the old spans. Node and pinned
fontTools **4.61.1** must agree on the entire repertoire and negative list;
the script-data revision is asserted, not guessed from a package version.
Three deterministic Ahem-derived fonts (public-domain/CC0 source attributed
above) supply Armenian-only `ccmp`, mark/mkmk anchors and physical-face
sentinel advances. **122** explicit HarfBuzz contracts comprise 96 positives,
each of five negatives in four contexts, four ordinary/Inherited controls
and two named/installed Inherited-mark matches.

```sh
python3 -m pip install --target build/821-python-deps fonttools==4.61.1 uharfbuzz==0.52.0
PYTHONPATH=build/821-python-deps python3 tests/font/821-make-armenian-script-fixtures.py
make suite SUITE=tests/suites/821-armenian-script-itemization.cpp
python3 tests/font/821-build-cli-fixture.py
python3 tests/font/821-check-armenian-script-render.py
# After pushing, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/821-armenian-script-itemization.cpp
# Alone with a preserved pristine-main configured host:
python3 tests/font/821-measure-armenian-script-cost.py --before build/821-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp`; PNG ink/area comes
from independent fontTools/HarfBuzz expectations. Pristine **107/122 →
122/122**, native baseline check **3472** at U+0530; corrected **4473 normal
+ 4473 canonical ASan/UBSan checks**, no report, pass. Full 820-suite
regressions, sixteen earlier font CLI checks, strict 119-page RGBA comparison,
fuzzing and isolated costs pass. General ScriptExtensions, wider
fallback, future Unicode-version adoption and real-font parity remain open.
See [Phase 821](../../docs/phases/821-armenian-script-identity.md).

## Phase 825: Thai identity excludes baht and 41 unassigned block holes

`825-make-thai-script-fixtures.py` independently exhausts all **86** Unicode
17 Thai scalars and **42** non-Thai block values. Node and fontTools 4.61.1
must agree over the entire scalar space; Scripts-17.0.0 is asserted. Three
deterministic Ahem-derived fonts (public-domain/CC0 source attributed above)
supply Thai-only `ccmp`, mark/mkmk anchors and physical-face sentinels.
**292** explicit HarfBuzz contracts include 86 positive features, 32
named/installed Thai-mark matches, every negative in four contexts, four
ordinary/Inherited controls and two named/installed Inherited-mark matches.

```sh
python3 -m pip install --target build/825-python-deps fonttools==4.61.1 uharfbuzz==0.52.0
PYTHONPATH=build/825-python-deps python3 tests/font/825-make-thai-script-fixtures.py
make suite SUITE=tests/suites/825-thai-script-itemization.cpp
python3 tests/font/825-build-cli-fixture.py
python3 tests/font/825-check-thai-script-render.py
# After pushing, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/825-thai-script-itemization.cpp
# Alone with a preserved pristine-main configured host:
python3 tests/font/825-measure-thai-script-cost.py --before build/825-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp`; independent
fontTools/HarfBuzz expectations predict PNG ink/area. Pristine **166/292 →
292/292**, native baseline check **4275** at U+0E00; repaired **10604 normal
+ 10604 canonical ASan/UBSan checks**, no report, pass. Full 826-suite
regressions, seventeen earlier font CLI checks, strict 119-page RGBA
comparison, fuzzing and isolated costs pass. General ScriptExtensions, wider
matching, shaping completeness and reference-browser parity remain open.
See [Phase 825](../../docs/phases/825-thai-script-identity.md).

## Phase 833: Lao identity excludes 45 unassigned block holes

`833-make-lao-script-fixtures.py` independently exhausts all **83** Unicode
17 Lao scalars and **45** unassigned values in the old block span. Node and
fontTools 4.61.1 must agree over the entire scalar space; Scripts-17.0.0 is
asserted. Three deterministic Ahem-derived fonts (public-domain/CC0 source
attributed above) supply Lao-only `ccmp`, mark/mkmk anchors and physical-face
sentinels. **303** explicit HarfBuzz contracts include 83 positives, 34
named/installed Lao-mark matches, each negative in four contexts, four
ordinary/Inherited controls and two named/installed Inherited-mark matches.

```sh
python3 -m pip install --target build/833-python-deps fonttools==4.61.1 uharfbuzz==0.52.0
PYTHONPATH=build/833-python-deps python3 tests/font/833-make-lao-script-fixtures.py
make suite SUITE=tests/suites/833-lao-script-itemization.cpp
python3 tests/font/833-build-cli-fixture.py
python3 tests/font/833-check-lao-script-render.py
# After pushing, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/833-lao-script-itemization.cpp
# Alone with a preserved pristine-main configured host:
python3 tests/font/833-measure-lao-script-cost.py --before build/833-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp`; independent
fontTools/HarfBuzz expectations predict PNG ink/area. Pristine **168/303 →
303/303**, native baseline check **4239** at U+0E80; repaired **11000 normal
+ 11000 canonical ASan/UBSan checks**, no report, pass. Full 829-suite
regressions, eighteen earlier font CLI checks, strict 119-page RGBA
comparison, fuzzing and isolated costs pass. General ScriptExtensions, wider
matching, shaping completeness and reference-browser parity remain open.
See [Phase 833](../../docs/phases/833-lao-script-identity.md).

## Phase 854: Thaana identity excludes fourteen unassigned block holes

`854-make-thaana-script-fixtures.py` independently exhausts all **50** Unicode
17 Thaana scalars and **14** block holes. Node and fontTools 4.61.1 agree over
the entire scalar space; Scripts-17.0.0 is asserted. Three deterministic
Ahem-derived fonts (public-domain/CC0 source attributed above) supply
Thaana-only `ccmp`, mark/mkmk anchors and physical-face sentinels. **134**
explicit HarfBuzz contracts include 50 positives, 22 named/installed mark
matches, each negative in four contexts and six ordinary/Inherited/matching
controls. Native expected Thaana rows are visual **RTL**; supplemental
starter-inspection controls request logical order explicitly.

CSS paragraph bidi is separate: python-bidi 0.6.7's Python implementation
preserves original source indices, and its independent Rust engine must
agree on the display string of every contract. These visual clusters plus
fontTools/HarfBuzz outlines predict PNG ink/area, not an engine rendering.
The configured host invokes unmodified `src/main.cpp`.

```sh
python3 -m pip install --target build/854-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7
PYTHONPATH=build/854-python-deps python3 tests/font/854-make-thaana-script-fixtures.py
make suite SUITE=tests/suites/854-thaana-script-itemization.cpp
python3 tests/font/854-build-cli-fixture.py
python3 tests/font/854-check-thaana-script-render.py
# After pushing, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/854-thaana-script-itemization.cpp
# Alone with a preserved pristine-main configured host:
python3 tests/font/854-measure-thaana-script-cost.py --before build/854-cli-before --reps 31
```

Pristine **92/134 → 134/134**, native baseline check **2608** at U+07B2;
repaired **4908 normal + 4908 canonical ASan/UBSan checks**, no report,
pass. Full 834-suite regressions, nineteen earlier font CLI checks, strict
119-page RGBA comparison, fuzzing and isolated costs pass. General
ScriptExtensions, wider matching/shaping, general bidi coverage and
reference-browser parity remain open. See
[Phase 854](../../docs/phases/854-thaana-script-identity.md).

## Exact N’Ko identity (Phase 863, finding 863)

The independent `tests/font/863-make-nko-script-fixtures.py` generator
exhausts Unicode 17 Script=Nko with Node and fontTools 4.61.1, agreeing on
**62** positives and two unassigned holes **U+07FB/U+07FC**. **96** explicit
HarfBuzz contracts use RTL for N’Ko and LTR for Latin/Coptic. Python-bidi
0.6.7 Python source-index tracking must agree with its separate Rust display
engine for each CLI paragraph. Fixture glyph outlines and visual clusters,
not this engine’s output, predict ink/area. Named/installed matching controls
cover ranges, weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/863-python-deps python3 tests/font/863-make-nko-script-fixtures.py
make suite SUITE=tests/suites/863-nko-script-itemization.cpp
python3 tests/font/863-build-cli-fixture.py
python3 tests/font/863-check-nko-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/863-nko-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/863-measure-nko-script-cost.py --before build/863-cli-before --reps 31
```

Generator passes and regenerates byte-identically. On `6244d3b`, CLI
**90/96 → 96/96**, **3540 normal + 3540 canonical ASan/UBSan checks** pass
with no report. Full **849-suite** gates, all **20** earlier font CLI controls,
strict **119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, joining/shaping, bidi/browser parity,
matching and discovery remain open. No speedup claim.

## Complete Syriac identity (Phase 871, finding 871)

`tests/font/871-make-syriac-script-fixtures.py` exhausts Unicode 17
Script=Syriac with independently versioned Node/fontTools inventories:
**88** positives, **11** previously omitted supplement letters and three
unassigned block holes **U+070E/U+074B/U+074C**. **162** explicit HarfBuzz
contracts use RTL for Syriac and LTR for Latin/Coptic. Python-bidi 0.6.7
Python source-index tracking must agree with its separate Rust display
engine for each CLI paragraph. Fixture outlines and visual clusters, not
this engine’s output, predict ink/area. Matching controls cover range,
weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/871-python-deps python3 tests/font/871-make-syriac-script-fixtures.py
make suite SUITE=tests/suites/871-syriac-script-itemization.cpp
python3 tests/font/871-build-cli-fixture.py
python3 tests/font/871-check-syriac-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/871-syriac-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/871-measure-syriac-script-cost.py --before build/871-cli-before --reps 31
```

Generator regenerates byte-identically. On `e757884b`, CLI **142/162 →
162/162**, **5916 normal + 5916 canonical ASan/UBSan checks** pass with no
report. Full **854-suite** gates, all **21** earlier font CLI controls, strict
**119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, Syriac joining/shaping, bidi/browser
parity, matching and discovery remain open. No speedup claim.

## Exact Hebrew identity (Phase 890, finding 890)

`tests/font/890-make-hebrew-script-fixtures.py` exhausts Unicode 17
Script=Hebrew with independent Node/fontTools inventories: **134** positives
and **29** unassigned holes from the two old block spans. **360** explicit
HarfBuzz contracts use RTL for Hebrew and LTR for Latin/Coptic. Python-bidi
0.6.7 Python source-index tracking must agree with its separate Rust display
engine for every CLI paragraph. Font outlines and visual clusters, not this
engine’s output, predict ink/area. Matching controls cover ranges,
weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/890-python-deps python3 tests/font/890-make-hebrew-script-fixtures.py
make suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
python3 tests/font/890-build-cli-fixture.py
python3 tests/font/890-check-hebrew-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/890-measure-hebrew-script-cost.py --before build/890-cli-before --reps 31
```

Generator regenerates byte-identically. On `7870ba8f4`, CLI **273/360 →
360/360**, **13044 normal + 13044 canonical ASan/UBSan checks** pass with
no report. Full **858-suite** gates, all **22** earlier font CLI controls,
strict **119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, Hebrew shaping/reordering, bidi/browser
parity, matching and discovery remain open. No speedup claim.

## Arabic Extended-C itemization (Phase 912, finding 912; in progress)

`tests/font/912-make-arabic-script-fixtures.py` independently exhausts
Unicode 17 Script=Arabic (Node/fontTools4.61.1 inventories agree over all
scalars), selecting **21** assigned Extended-C characters and guarding all
**43** holes in four contexts. **213** explicit HarfBuzz12.1.0 contracts
include RTL Arabic, named/installed marks and Arabic-digit policy controls.
CLI expectations use Unicode17 unicodedata2 bidi classes with Python UAX9
source-index tracking, cross-checked by Rust UAX9 on distinct older
class-equivalent representatives; these paragraphs have no brackets, explicit
formatting or mirroring. This is not a claim that Rust knows every new
Unicode17 assignment. Font outlines and visual clusters, never engine
screenshots/tables, predict ink/area. Wider Arabic repertoire remains open.

```sh
PYTHONPATH=build/912-python-deps python3 tests/font/912-make-arabic-script-fixtures.py
make suite SUITE=tests/suites/912-arabic-script-itemization.cpp
python3 tests/font/912-build-cli-fixture.py
python3 tests/font/912-check-arabic-script-render.py
# Push first; run exclusively:
make -j2 asan-suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Alone, preserved pristine configured host:
python3 tests/font/912-measure-arabic-script-cost.py --before build/912-cli-before --reps 31
```

CLI **180/213 → 213/213**, native **7752 checks** pass on `5c838436d` with
fixture head `b089c33b3`. Sanitizer, broad gates, prior CLI controls and costs
are pending. No general joining/bidi/matching, discovery or loading claim.

Phase 912 bidi provenance: the committed, SHA256-pinned Unicode17
`912-DerivedBidiClass-17.0.0.txt` supplies explicit classes and normative
`@missing` defaults; unicodedata2 17.0.0 must independently agree on assigned
fixture scalars. Source revision:
`unicode-org/unicodetools@48afe632bf194a20bcd27c3488b49dc23274b684`,
`unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt`. Original header
and Unicode License V3 are retained (`912-Unicode-LICENSE.txt`). Thus the
AL default is checked from upstream data, not assumed from engine behavior.


## Phase 927: local danda context without losing Indic boundaries

`tests/font/927-make-devanagari-script-fixtures.py` pins fontTools4.61.1
(Unicode17) and uharfbuzz0.52.0/HarfBuzz12.1.0. Independent Node Unicode17
inventory agrees over every scalar:164 Script=Devanagari; both danda are
Common with Devanagari ScriptExtensions membership. Four deterministic
Ahem-derived fonts specify211 explicit font/script contracts. A nominal
font without nukta coverage isolates ten precomposed scalar plan witnesses
from the separate known normalization gap. Rich-font
`927-check-devanagari-script-render.py --diagnostic-normalization` remains
0/10, exit1; `--diagnostic-context` remains0/2 for Latin word-spaced danda.
Neither red diagnostic is converted into a passing floor.

Run `927-build-cli-fixture.py` after `make all`, then the checker. The native
`tests/suites/927-devanagari-script-itemization.cpp` additionally guards
owners, UTF8 clusters, bounded matching, source/style/range/member order and
actual layout. The final Common resolver preserves Dev2 at either Indic
boundary and retains its legacy no-boundary plan for isolated word shaping;
this is bounded compatibility, not general ScriptExtensions/browser parity.

`927-build-browser-trial.py` plus `tools/watch/try.sh` independently compares
209 real browser/main/PR geometry questions: ten mended, zero LOST; eight
existing mismatches remain. The initial Common-only draft lost four mixed
cases and was rejected before landing. See
[Phase 927](../../docs/phases/927-devanagari-script-itemization.md),
[the normalization task](../../docs/tasks/927-devanagari-nukta-normalization.md)
and [the word/digit-context task](../../docs/tasks/927-danda-loses-paragraph-context.md).

## Phase 955: font-aware Indic normalization

`955-make-nukta-fixtures.py` pins fontTools4.61.1, unicodedata2 17.0.0 and
uharfbuzz0.52.0/HarfBuzz12.1.0. Seven Ahem-derived fonts distinguish nominal
composites, components, missing coverage, absent CGJ and absent space.
237 direct-face contracts plus six two-face fragment ink contracts cover
Indic no-short-circuit normalization, U+0931 exemption, original-mark
recomposition, selectors, clusters, anchors and the32-mark sort cap. No
engine shaping answers or Unicode tables generate the oracle.

Native and canonical published sanitizer: **10273 checks**; configured CLI
**89/162 →162/162**. After `make all`, build the host with
`927-build-cli-fixture.py --output build/955-cli`, then run
`955-check-nukta-render.py`. Phase927 script controls remain211/211;
its formerly red normalization diagnostic is now10/10. The separate context
diagnostic is not declared fixed.

`955-build-browser-trial.py` and `tools/watch/try.sh` ask375 independent
Chromium/main/candidate questions: **73 mended, zero LOST**. Fourteen
unchanged disagreements remain: eight old927 context cases and six
inherited-only face-fragment geometries (browser52px vs engine32px).
Rejected drafts lost two absent-CGJ widths or painted extra no-space ink;
all witnesses remain in the controls, not follow-up regressions.

Indic ignorables without a space glyph are omitted after GSUB/GPOS and
attachment propagation, preserving barriers and indices. CGJ retention
requires strong Devanagari in the selected face fragment; inherited-only
fallback fragments keep their old matching policy. The
[unchanged non-Indic counterpart](../../docs/tasks/955-non-indic-ignorables-without-space-paint-notdef.md)
remains open. Final-source broad915 suites, earlier CLI controls, strict119
same-main pixel pages, exclusive fuzz and isolated main/copy/candidate costs
are tracked in [Phase955](../../docs/phases/955-font-aware-devanagari-nukta-normalization.md).

## Phase 977: invisible output without a space glyph

`977-make-ignorable-fixtures.py` builds six tiny CC0 geometric fonts from
scratch using fontTools4.61.1 and pins uharfbuzz0.52.0/HarfBuzz12.1.0 for690
independent contracts. The native suite checks690 direct and576 public
cases (16992 checks), including real missing notdef, real-space slots,
GSUB-consumed controls, cmap14, source clusters, owners, marks/ligatures,
16 script witnesses and both logical/visual RTL. No Unicode classification,
normalization or font matching policy changes.

After `make all`, use `927-build-cli-fixture.py --output build/977-cli`.
`977-check-ignorable-render.py` gives339/516 main→516/516 candidate against
HB-derived spatial ink. `--diagnostic-fragments` keeps ten intentionally red
pre-existing RTL joiner paint/context cases separately; they are not
output-policy failures or converted to a passing floor.

`977-build-browser-trial.py` with `tools/watch/try.sh` asks526 independent
geometry questions; all widths already agree on main and candidate.
`977-check-browser-ink.py` independently materializes all526 pages and
compares full-viewport Chromium PNGs with main/candidate ink (Pillow11.3.0
for RGB/RGBA decoding). The actual ink trial finds177 mended, zero LOST,
with ten unchanged paint/context mismatches; it does not clip ink to the
advance width. Do not replace it with the width trial. See
[Phase977](../../docs/phases/977-default-ignorables-without-space.md) for final
published sanitizer, broad/fuzz/pixel gates, costs and completion status.
