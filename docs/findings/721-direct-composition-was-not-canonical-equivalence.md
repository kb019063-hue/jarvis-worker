# Finding 721: direct composition was not canonical equivalence

## What was wrong

The isolated base + mark font matcher equated canonical equivalence with one
lookup of the original codepoints. It missed singleton aliases and recursive /
reordered decompositions, including `A + U+0341`, `Å + acute` and `Â + dot below`.
Even choosing a composite-only font is insufficient when font-aware shaping
preserves unsupported intermediate characters. Baseline configured real CLI
passes **7/20** independently specified cases.

## What changed

Phase 721 retains direct lookup as a fast path, then uses canonical NFD,
stable CCC ordering and full composition to recognize a single NFC equivalent
for the existing isolated two-scalar matching unit. The internal named and
installed matchers report when only that eligible representation succeeded;
that branch shapes the NFC scalar with the original base's byte cluster.
Literal-pair matches still shape the original input. Unicode-range and actual
coverage must correspond, not merely the font's nominal cmap in isolation.
No compatibility normalization or broader segmentation is introduced.

## Verification

`make suite SUITE=tests/suites/721-normalized-font-pairs.cpp` passes **8910
checks**, including **1165** canonical pair spellings independently generated
from Python Unicode 14 NFD/NFC, plus exact fontTools/HarfBuzz expected runs,
style/range/lazy/ownership/byte-cluster/layout checks and negative controls.
The same **8910 checks pass under canonical ASan/UBSan**, with no report.
`python3 tests/font/721-build-cli-fixture.py` then
`python3 tests/font/721-check-normalized-pair-render.py` improves configured
real CLI ink/area **7/20 → 20/20**. HarfBuzz shapes the independently computed
single NFC character for the canonical CSS branch, not the original unsupported
alias sequence; it is not a CSS family matcher.
Full regressions pass (750 suites), existing strict pixels remain identical
across 116 pages, and isolated fuzzing reports no findings. The 31-repeat
rotating baseline/copy/current costs show no material unchanged-work regression;
no speedup is claimed, especially for the deliberately changed alias pixels.
See [Phase 721](../phases/721-canonical-nfc-font-pairs.md) for pinned versions,
reproduction, final sanitizer/regression results and controlled costs.

## Still open

The matching unit remains an isolated base + one nonzero-CCC mark. Complete
UAX #29/multi-mark and larger-cluster canonical matching, composite-member
aggregation, broader shaping/presentation and discovery/loading policy remain
open under [task 656](../tasks/656-general-family-list-fallback.md).
