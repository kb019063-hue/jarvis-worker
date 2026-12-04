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

## Final gates

On implementation `cdf6cc1b`, expanded suite `f8aa49cc` / `7b9ed8f6`, and
older negative-control clarification `13b71303`, compared with pristine main
`10aba3e6`:

- **4019 normal + 4019 canonical ASan/UBSan checks** (sanitizer on `7b9ed8f6`,
  before the older-suite-only negative-control clarification), no report.
- Full plain **757/757 suites + 114 cross-origin checks**, all passing.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** (254 listed,
  zero unlisted failures). No floor or expectation ledger was lowered.
- Differential parse5 **6000** generated pages, zero corrected differences;
  XML **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render **73/75 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict pristine-main/current comparison of all
  **75 + 41** pages has **zero changed RGBA pixels**, tolerance zero.
- Existing font CLI 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
  707 **14/14**, 693 **14/14**, 718 **15/15**, 721 **20/20**; new 734 **26/26**.
- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations, **2400** media,
  **5009** colors, Brotli **53** valid / **49** cap / **6** invalid / **2000**
  mutations; network **57** curated + **150** mutations, all four planted
  faults caught. No findings.
- `make metrics`, `make check-numbers`, suite/document shape, Python compile,
  diff whitespace and deterministic font/manifest regeneration checks pass.

The first full run caught an old Phase 707 test assumption: an unsupported
multi-mark continuation could now correctly select the real installed primary
(which that older suite leaves intact). Its negative now uses a selector-
extended multi-mark boundary that must be excluded independently of installed
coverage. The original complete triple is a new positive. Phase 718 likewise
keeps an unsupported-full-run negative and adds a supported full-run positive.
No production workaround or expected floor change was needed.

## Controlled costs

`734-measure-multimark-cost.py --before build/734-cli-before --reps 31`, run
alone after fuzzing. 200-block pages, one warmup, **31 repetitions per binary**,
rotating pristine-main configured host / identical copied host / current host.
Each first-four case asserts identical decoded pixels; the last three assert
intentionally changed pixels and are **not identical work**. Native child
median wall milliseconds, with current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 45.073 | 46.114 | 45.610 | 26368 |
| Ordinary text | 47.718 | 46.740 | 49.526 | 25736 |
| Direct pair | 46.416 | 46.153 | 46.829 | 25896 |
| Unsupported full run | 46.998 | 46.932 | 46.243 | 25984 |
| Named literal (changed work) | 45.284 | 45.043 | 45.298 | 25872 |
| Named NFC (changed work) | 46.314 | 46.193 | 44.812 | 25992 |
| Installed (changed work) | 45.730 | 46.820 | 47.679 | 25944 |

The ordinary page's first median was **+3.8%** against main, larger than that
run's identical-copy drift (up to **2.4%**). An independent isolated repeat,
with the same binaries and 31 repetitions, gave:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 46.176 | 46.225 | 45.823 | 26356 |
| Ordinary text | 47.776 | 47.236 | 48.301 | 25724 |
| Direct pair | 46.394 | 46.236 | 46.508 | 25868 |
| Unsupported full run | 45.665 | 46.567 | 46.295 | 25972 |
| Named literal (changed work) | 44.205 | 43.492 | 44.650 | 25876 |
| Named NFC (changed work) | 47.047 | 47.503 | 44.633 | 25956 |
| Installed (changed work) | 44.932 | 45.068 | 44.592 | 25876 |

Repeat unchanged-work medians are about **−0.8% to +1.4%**, versus up to
**2.0%** identical-copy drift; ordinary is **+1.1%**. Both runs are disclosed:
this is small single-digit process/layout variation, **not a speedup claim**
or a new performance floor. Peak RSS stays about 25–26 MiB; no memory-saving
claim. No new matching allocation or cache was introduced. Production CLI
binary **16562880 → 16563440 bytes (+560)**; configured host **16572104 →
16580848 (+8744)** includes its linked setup and is not production binary size.

## Still open

Full UAX #29 segmentation, CCC-zero/script-specific and cross-script cluster
matching, over-32-scalar units, arbitrary larger single-NFC matching,
composite-member aggregation, broader shaping/presentation, platform discovery
and asynchronous font loading remain open under task 656. Within-face shaping
normalization and the legacy single-family RTL fallback heuristic are unchanged.
