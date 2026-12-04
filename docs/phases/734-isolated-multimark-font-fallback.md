# Phase 734: an isolated starter and its marks choose one font

## What was wrong

The roadmap's Tier 1 font-fallback path recognized only an isolated starter
plus one nonzero-CCC mark. A second mark disabled cluster matching completely:
a nominal base cmap hit could hide a later named or installed face that
supports the entire sequence. A font holding the single NFC equivalent of
`A + ring + acute` could not win either. This continues task 656 and Phase 721.

## Scope and change

Match one starter followed by **1–31 nonzero-CCC marks**, all in the same
itemized script, with the existing isolated boundary exclusions. At most 32
input scalars qualify. A following mark, variation selector, join control or
other grapheme continuation rejects the entire candidate, not just its suffix.
Leading marks and join-control prefixes do not start this operation.

Within each style-selected named family, a physical member must support every
literal input scalar, with every scalar range-eligible, or the single canonical
NFC scalar, with that scalar range-eligible. Family order is preserved; newest
members of the same style/weight are tried first. An unsupported literal member
cannot donate one mark to another. Installed whole-unit fallback follows named
misses and keeps the same primary/loaded/discovered order and 24-valid-face cap.

The matcher passes a non-owning span into the already decoded input, not a new
allocation. The canonical branch retains Phase 721's 32-scalar stack NFD buffer,
stable canonical ordering and full single-result composition, now across the
whole candidate. Pair direct-composition remains the fast path. Normalization
buffer overflow fails closed; literal full coverage can still qualify. Only a
canonical-only match substitutes the NFC scalar, consuming all original marks
and retaining the starter's original byte cluster. Literal matches still shape
original input, including font-aware normalization and GPOS mark stacking.
Nominal/selector APIs, retained owners and synthetic slant are unchanged.

This is a bounded matching slice, **not general UAX #29 grapheme segmentation**
or full script shaping support. CCC-zero marks, cross-script sequences, larger
clusters, cross-member aggregation, wider discovery and loading policy remain
open.

## Independent verification

`tests/font/734-make-multimark-fixtures.py` uses fontTools 4.69.1, Python
Unicode 14.0.0 and uharfbuzz 0.52.0 / HarfBuzz 12.1.0, independently of the
engine's Unicode 17 tables. It derives **583** canonical multi-mark spellings
from Unicode decompositions, canonical-order permutations and singleton mark
aliases. This is not claimed to enumerate all Unicode 17 spellings. Each
inventory match is range-gated to the independently expected NFC scalar so
shared outlines cannot conceal a wrong normalization result.

Four fonts derive from the attributed public-domain/CC0 Ahem: a base-only face,
a partial face, a full literal face with distinct mark classes and mark-to-mark
positioning, and an NFC-only face. Base advances differ (20/40/60px). The
manifest records hashes, cmap and versions. Explicit CSS matching contracts
choose the face; HarfBuzz then independently shapes the selected literal run
or NFC scalar. HarfBuzz is not a CSS family matcher. The CLI pixel oracle uses
independently calculated solid glyph rectangles and the existing independent
PNG reader, not a screenshot of another browser.

The configured CLI host uses existing public objects to supply deterministic
primary and installed paths, then invokes the unmodified application entry
point. It is not default platform discovery, a production switch or a special
shaping path.

```sh
python3 -m pip install --target build/734-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/734-python-deps python3 tests/font/734-make-multimark-fixtures.py
# On pristine main, before edits:
make -j2 all
cp build/litebird build/litebird-before-734
python3 tests/font/734-build-cli-fixture.py --output build/734-cli-before
python3 tests/font/734-check-multimark-render.py --binary build/734-cli-before
# After edits:
make -j2 all
make suite SUITE=tests/suites/734-multimark-font-fallback.cpp
python3 tests/font/734-build-cli-fixture.py
python3 tests/font/734-check-multimark-render.py
# After pushing, canonical own-suite sanitizer:
make -j2 asan-suite SUITE=tests/suites/734-multimark-font-fallback.cpp
```

Pristine-main `10aba3e6` / claim `30f03a0` configured CLI passes **2/26**;
implementation `cdf6cc1b` with expanded controls `f8aa49cc` / `7b9ed8f6`
passes **26/26**.
The original 24-case set was 2/24 → 24/24; two Hebrew RTL cases were then
added and are included in the final count. Installed RTL uses an explicit
family list with a range-ineligible trap, as Phase 718 did, so it measures
ordered matching rather than the unchanged legacy single-family RTL run
heuristic. It is not a claim to fix that heuristic.

CSS Fonts 4 cluster matching steps 1.1/1.2 describe support for **b + c1 +
c2…**, and step 2.2 permits installed full-cluster fallback. The pinned source
is CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs).
This work broadens the previous implementation slice, not that specification.

Canonical own-suite ASan/UBSan on that tree passes **4019 checks**, including
all **583** inventory spellings and **26** exact expected runs, no report.
The expanded controls cover the inclusive 32-input-scalar boundary, an
in-bound input whose NFD expansion exceeds the separate temporary bound,
unsupported/excluded/CCC-zero/selector/joined continuations, partial members,
no cross-member aggregation, style/weight/ranges and lazy failed sources,
installed valid-face cap, owner survival across resets and positive-cache
eviction, nominal APIs, original byte clusters, slant and actual CSS layout.

Final normal/regression, fuzz and isolated costs will be recorded here after
their runs. No speedup is claimed.
