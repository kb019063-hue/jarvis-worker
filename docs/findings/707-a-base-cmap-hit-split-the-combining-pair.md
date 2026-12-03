# Finding 707: a base cmap hit split the combining pair

## What was wrong

The first family covering the nominal base could split it from a combining
mark, hiding a later family's complete pair or supported canonical composite.
This was observable through the real HTML/CSS/PNG CLI, not just registration:
only **3/14** independently specified pair cases passed before this change.

## What changed

Phase 707 matches an isolated base + one nonzero-CCC mark against the named
family list before splitting. Within each family, style/weight precedes
coverage and eligible members remain newest first. One physical member must
supply the pair or a direct canonical composite, with unicode-range eligibility
for the corresponding representation checked before loading. Existing source
failure memoization and retained glyph owners are reused.

## Verification

`make suite SUITE=tests/suites/707-named-combining-pairs.cpp` compares explicit
CSS family contracts with fontTools/NFC/HarfBuzz glyph/advance/offset/cluster
rows, plus style/range/lazy/lifetime/layout checks: **589** plain and **589**
canonical ASan/UBSan checks pass, with no sanitizer report.
`python3 tests/font/707-check-combining-render.py --binary build/litebird`
now prints **14/14**, including exact raised-mark area witnesses.
See [Phase 707](../phases/707-named-combining-pair-matching.md) for pinned
versions, commands, full regression results and controlled time/RSS costs.

## Still open

This is a bounded named-family pair slice, not UAX #29 segmentation or a
general NFC matcher. Multi-mark clusters, broader canonical equivalence,
composite-member aggregation, installed whole-cluster matching and wider
script/emoji shaping policy remain open under
[task 656](../tasks/656-general-family-list-fallback.md).
