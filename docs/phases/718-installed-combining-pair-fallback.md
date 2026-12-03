# Phase 718: search installed fonts before splitting a combining pair

## What was wrong

Phase 707 matched isolated base + one nonzero-CCC mark across named CSS
families, including direct canonical composites. A named miss still selected
the nominal base without asking whether an installed font supported the
pair. A later installed whole-pair/composite face could not win if the first
named family or primary already covered that base. This continues ROADMAP
Tier 1 fonts / Wave 1 and task 656, not general grapheme matching.

## What changed

After the bounded named-pair search misses, search the requested regular/bold
primary, loaded fallback faces, then remaining discovered paths for nominal
coverage of both characters or their direct canonical composite. Reuse the
installed search that serves nominal and FE0E/FE0F matching. Stop at the first
supporting face, keeping discovery order and the **24 valid active-face cap**.
A failed pair search returns null, so the existing nominal named/base
fallback procedure still runs instead of prematurely choosing the primary.

Named pair support remains ahead of installed support, even when the primary
supports the pair. Installed faces use the existing italic synthesis. The
mark stays on the chosen base face; existing normalization/shaping maps the
pair to glyphs and source-byte clusters. Installed shared owners are already
stable from Phase 693 and are retained in emitted glyphs across further loads,
file deletion and fallback-list resets. Primary faces still belong to the
renderer itself; raw nominal API pointers retain their existing lifetime.

The recognizer and direct-composition lookup are exactly Phase 707's bounded
slice. No broader segmentation, general NFC normalization, style selection,
platform discovery, failed-file retention or new cache policy is introduced.
Selectors and the legacy single-family RTL heuristic keep their old paths;
a successful pair can override that heuristic for the pair itself.

CSS Fonts 4 **Cluster matching**, pinned at CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs),
step 2 permits installed fallback for combining clusters, while requiring it
for variation selectors. This change chooses that **optional policy** for
isolated pairs within the existing discovered set/cap. It does not claim
mandatory system-wide coverage or full implementation of the cluster rules.

## Independent evidence and reproduction

The oracle reuses Phase 707's public-domain/CC0 Ahem derivatives and adds
`718-second.ttf`, a disjoint PUA base + acute with a 4em sentinel/advance.
`718-make-installed-pair-oracle.py` uses fontTools **4.69.1**, Python Unicode
**14.0.0** NFC, and uharfbuzz **0.52.0 / HarfBuzz 12.1.0**, reads back cmap
and metrics, and records hashes/versions and exact glyph/advance/offset/byte-
cluster rows. Expected face choices are explicit policy contracts; HarfBuzz
shapes the selected runs, **not CSS font fallback**. Repeated generation is
byte-identical. Every ordinary outline is a known 20px square; uncomposed
marks are known 4px squares with explicit GPOS anchors.

The test host uses the existing public fallback-path API, configures any
existing primary objects with the base-only fixture, and invokes the
**unmodified application entry point**, whose symbol is renamed at compile
time. Primary configuration ensures host system coverage cannot mask the
installed search. It neither installs fonts into system directories nor adds
a production CLI/environment test switch. Bitmap-only hosts still exercise
installed fixtures. The independent PNG reader checks absolute ink extent
and black area, including raised marks. An explicit base/trap family list
keeps the legacy single-family RTL continuation out of the expected-run
contract; the trap is mark-only and is not fetched for these pairs.
This is a configured real CLI, not
an assertion about default OS discovery or browser screenshot parity.

```sh
python3 -m pip install --target build/718-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/718-python-deps python3 tests/font/718-make-installed-pair-oracle.py
# Before engine edits, preserve both the binary and configured host:
make -j2 all
cp build/litebird build/litebird-before-718
python3 tests/font/718-build-cli-fixture.py --output build/718-cli-before
# After engine edits:
make -j2 all
make suite SUITE=tests/suites/718-installed-combining-pairs.cpp
python3 tests/font/718-build-cli-fixture.py
python3 tests/font/718-check-installed-pair-render.py --binary build/718-cli
# Push first, then canonical own-suite sanitizers:
make -j2 asan-suite SUITE=tests/suites/718-installed-combining-pairs.cpp
# Alone, after all other checks finish:
python3 tests/font/718-measure-installed-pair-cost.py --before build/718-cli-before --reps 31
```

Baseline `e15fc11` / main `bca81807`: **4/15** configured CLI cases pass;
the standalone suite fails its first installed whole-pair case. Coverage
includes named-before-installed, installed whole/composite discovery order,
Greek, Hebrew, supplementary base/mark, Å + acute → Ǻ, two installed faces
loaded in one string, requested regular/bold primary, synthetic italic,
already-loaded nominal misses, invalid/missing paths, lazy stopping, cap/reset,
retained owners, nominal API behavior, multi-mark/join-context exclusions,
and actual CSS layout. The focused normal suite now passes **626 checks**;
configured CLI improves **4/15 → 15/15**. Engine/test commit `295727db`:
**626 normal + 626 canonical ASan/UBSan checks pass**, with no sanitizer
report. Primary-specific checks are conditional on existing system primaries;
this host exercises separate regular and bold primaries. Installed fixtures
also run on bitmap-only hosts. Documentation-only head `8dfbbbc7`:

- Full plain **741/741 engine suites + 114 cross-origin checks**.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero new. No floor or expectation changes.
- Differential parse5 **6000** pages, zero corrected differences; XML
  **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render assertions **73/75 + 2 recorded failures**, body-origin **41/41**,
  Canvas PNG readback **45016/45016**. Strict before/after RGBA comparison
  across **116 existing pages: zero changed pixels**, tolerance 0.
- Existing font CLI: Phase 661 **12/12**, Phase 669 **3/3**, Phase 684
  **11/11**, Phase 686 **14/14**, Phase 707 **14/14**, and Phase 693
  configured CLI **14/14**. New configured CLI **15/15**.
- Byte-identical fixture regeneration, Python compilation, documentation /
  suite shape and `git diff --check` pass.

- Isolated `make -j1 fuzz`: zero findings, **400** parser mutations,
  **400** pipeline runs, **1927** original XML documents / **600** mutations,
  **2400** media cases, **5009** colors; Brotli **53** valid / **49** cap /
  **6** invalid / **2000** mutations. Parser/pipeline/XML use the sanitizer
  CLI; stock media/color/Brotli checks use normal probes. This is generic
  regression fuzzing, not a new font-specific mutation campaign.
- `make check-numbers` passes; the published suite count is left to the
  landing session as required.

### Controlled cost

With the machine otherwise idle, after all other gates finished:

```sh
python3 tests/font/718-measure-installed-pair-cost.py --before build/718-cli-before --after build/718-cli --reps 31
```

Native child-process medians, **31 rotating repetitions plus one warmup**,
baseline `e15fc11` / main `bca81807`, an identical baseline copy, and engine
`295727db` (documentation-only head `c99df690`). Each font workload has 200
text elements. The first four require exact RGBA equality; the final two
intentionally change the selected face and are not identical work. The
missing-pair workload supplies 24 valid base-only installed faces.

| Workload | Base ms / RSS KiB | Identical copy ms / RSS KiB | Current ms / RSS KiB |
| --- | ---: | ---: | ---: |
| System control | 41.959 / 26340 | 42.944 / 26368 | 42.469 / 26120 |
| Ordinary named text | 42.795 / 25644 | 44.352 / 25616 | 41.197 / 25360 |
| Named pair support | 41.296 / 25844 | 41.791 / 25800 | 42.046 / 25536 |
| Missing pair, 24 faces | 42.719 / 26216 | 41.427 / 26192 | 42.933 / 25920 |
| Installed whole pair | 41.278 / 25880 | 39.997 / 25796 | 42.311 / 25572 |
| Installed canonical composite | 40.990 / 25808 | 40.111 / 25836 | 40.638 / 25520 |

Current wall time ranges **-3.7% to +2.5%** against baseline; identical-copy
drift reaches **3.6%**. This does not establish a speed/RSS improvement or
exclude a small regression. Newly successful installed matches and pair
misses do real extra coverage work: remaining faces can be loaded once, and
already-loaded faces are scanned on later misses. No new cache hides it.
Production binary size is **16,494,528 → 16,494,536 bytes** on this compiler;
the configured CLI host remains **16,511,944 bytes**. These are observations,
not general code-size or memory gains. No floor or expectation is lowered.

## Still open

Complete UAX #29/multi-mark matching, general canonical equivalence beyond
direct pairs, aggregation across composite subset members, installed matching
for larger clusters, broader script/emoji/presentation policy, platform font
discovery beyond the existing directories/cap, async loading, successful-
source eviction refetch, installed-file failure retention and bounded family-
list resolution remain open. Nominal cmap coverage does not prove every
script's required shaping behavior. This is not complete CSS cluster fallback.
