# Phase 742: zero canonical combining class does not mean “not a mark”

## What was wrong

The roadmap's Tier 1 font-fallback matcher used nonzero canonical combining
class as its mark predicate. That omits many ordinary Unicode Mn/Mc/Me marks,
including enclosing signs and spacing vowel signs. A nominal base cmap hit
could therefore hide a later named or installed font supporting the full unit.
Pristine main `f29b3d4e` passes **2/26** configured CLI contracts.

## What changed

Reuse the existing HarfBuzz-derived Unicode 17 grapheme-continuation table,
whose contents are Mn/Mc/Me plus explicitly listed extra components. Exclude
those extras (join controls, halfwidth modifier letters, emoji modifiers and
tag components), default ignorables and every recognized variation selector.
The remaining ordinary marks, regardless of CCC, extend the isolated font
matching unit. No property table is duplicated and no new allocation or cache
is introduced. The existing 32-input-scalar bound and separate 32-scalar NFD
temporary bound remain unchanged.

The selected physical face must cover all original scalars and ranges, or the
single NFC equivalent and its range. Style/weight precedes coverage, named
family order precedes installed search, newest matching members precede older
ones. Canonical-only matches substitute the NFC scalar with original byte
clusters; literal matches shape original input. Spacing marks keep their font's
advance: recognizing a mark for selection is not permission to zero its width.
Existing owners, lazy sources, failure memoization, discovery order/caps,
nominal APIs and selector policy are reused.

A following excluded continuation rejects the entire candidate without a
prefix match. Leading marks and join-control prefixes remain excluded. This
is **not general UAX #29 segmentation**, complete script itemization, Indic
conjunct matching, emoji presentation policy or broader shaping support.

## Independent evidence

`742-make-zero-ccc-fixtures.py` uses fontTools 4.69.1, Python Unicode 14.0.0
CCC/category, fontTools script data and Node's Unicode 17 default-ignorable
property. Its **141** ordinary CCC-zero marks cover representative Inherited,
Common, Cyrillic, Devanagari, Thaana, Thai and Lao scripts. It is not claimed to
enumerate all Unicode 17 scripts or marks. Inventory cases assert face choice
and nonmissing glyphs in named and installed paths, **not full shaping parity
for every inventory script**. A separate out-of-block Devanagari U+A8FF
negative records the existing itemization gap (Common rather than Dev2); it
has actual cmap coverage but cannot bypass the same-script boundary. That
script-itemization work remains open, not fixed or silently counted as a pass.

Three public-domain/CC0 Ahem-derived fonts supply base-only, partial and whole
coverage. The manifest records hashes, cmap, versions and **26** explicit
CSS selection contracts. uharfbuzz 0.52.0 / HarfBuzz 12.1.0 independently shapes
those selected literal runs: glyph IDs, advances, x/y offsets and source byte
clusters are checked. HarfBuzz does not implement CSS family matching. Spacing
Mc glyphs retain 20px advances, separately from zero-advance Mn/Me mark glyphs.
Independent fontTools rectangle bounds plus HB positions predict CLI solid
black area and ink extent, read back by the independent PNG reader. This is
not another browser's screenshot oracle.

The test-only configured host supplies deterministic primary/fallback faces
through existing public objects, then invokes the unmodified application entry
point. It is not a production switch or default platform font discovery.

```sh
python3 -m pip install --target build/742-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/742-python-deps python3 tests/font/742-make-zero-ccc-fixtures.py
# Pristine main, before edits:
make -j2 all
cp build/litebird build/litebird-before-742
python3 tests/font/742-build-cli-fixture.py --output build/742-cli-before
python3 tests/font/742-check-zero-ccc-render.py --binary build/742-cli-before
# After edits:
make -j2 all
make suite SUITE=tests/suites/742-zero-ccc-font-fallback.cpp
python3 tests/font/742-build-cli-fixture.py
python3 tests/font/742-check-zero-ccc-render.py
# After pushing; own canonical sanitizer only:
make -j2 asan-suite SUITE=tests/suites/742-zero-ccc-font-fallback.cpp
# Run alone after other gates:
python3 tests/font/742-measure-zero-ccc-cost.py --before build/742-cli-before --reps 31
```

On implementation **`ef9bb914`**, the focused suite passes **3909 normal +
3909 canonical ASan/UBSan checks**, no sanitizer report. Configured real CLI
improves **2/26 → 26/26** against pristine main `f29b3d4e`. The suite covers
all positive inventory marks in named and installed paths, exact independent
runs, actual spacing advances, inclusive/over-bound units, before/after
exclusions with real cmap coverage, style/weight/range/member order, lazy
failure memoization, cross-member union rejection, installed valid-face cap,
retained owners across resets/eviction, slant, nominal APIs, supplementary byte
clusters and actual CSS layout.

CSS Fonts 4 cluster matching steps 1.1/1.2 describe a base and combining
characters, not a nonzero-CCC restriction. The pinned source is CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs).
The existing optional installed-search policy and single-NFC branch are
unchanged; this broadens only the recognized ordinary-mark slice.

## Final regression gates

On implementation `ef9bb914` (documentation-only head `392274dc`), compared
with pristine main **`f29b3d4e`**:

- Focused **3909 normal + 3909 canonical ASan/UBSan checks**, no report.
- Full plain **759/759 engine suites + 114 cross-origin checks**, all pass.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero unlisted. No floor or expectation ledger changed.
- parse5 differential **6000** generated pages, zero corrected differences;
  XML **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render **73/75 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict pristine-main/current comparison across
  **75 + 41** pages has **zero changed RGBA pixels**, tolerance zero.
- Earlier font CLI 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
  707 **14/14**, 693 **14/14**, 718 **15/15**, 721 **20/20**, 734 **26/26**.
  New configured CLI 742 **2/26 → 26/26**.
- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations, **2400** media,
  **5009** colors; Brotli **53** valid / **49** cap / **6** invalid / **2000**
  mutations; network **57** curated + **150** mutations, all four planted
  faults caught. No findings.
- `make metrics`, number/document/suite shape, Python compilation, diff
  whitespace and deterministic font/manifest regeneration checks pass.

## Controlled costs

Run alone after fuzzing: 200-block pages, one warmup and **31 measured
repetitions per binary**, rotating exact-main configured host / identical
copied host / current host. The first four cases assert identical decoded
pixels. The last four assert deliberately changed pixels and **are not
identical work**. Native child-process median wall milliseconds; current
median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 43.914 | 44.532 | 43.418 | 26112 |
| Ordinary text | 42.181 | 41.613 | 41.071 | 25316 |
| Nonzero-CCC pair | 41.505 | 40.647 | 39.699 | 25484 |
| Excluded continuation | 41.275 | 40.269 | 40.780 | 25408 |
| Named zero-CCC (changed work) | 40.431 | 39.675 | 41.111 | 25516 |
| Named mixed (changed work) | 39.997 | 39.380 | 39.203 | 25460 |
| Spacing Mc (changed work) | 41.621 | 40.877 | 41.485 | 25480 |
| Installed (changed work) | 41.621 | 40.776 | 40.920 | 25480 |

Unchanged-work medians vary about **−4.4% to −1.1%** against main, versus up
to **2.4%** identical-copy drift. **No speedup is claimed** from these small
process/layout differences; the changed-work cases are not regression
comparisons. Peak RSS remains about 25–26 MiB; no memory-saving claim.
Production CLI **16563504 → 16562792 bytes (−712)**; configured host
**16580912 → 16576104 (−4808)** includes its linked setup, not production
binary size. The matcher adds no allocation or retained cache. The persisted
harness reproduces the measurement; these times are not performance floors.

## Still open

Full UAX #29, Indic conjuncts and CCC-zero script-specific shaping, cross-script
or over-bound matching units, cross-member aggregation, general shaping
support beyond nominal cmap, platform discovery and asynchronous loading remain
open under task 656. Within-face normalization is not changed by this phase.
