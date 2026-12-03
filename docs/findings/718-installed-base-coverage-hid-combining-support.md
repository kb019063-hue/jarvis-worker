# Finding 718: installed base coverage hid combining-pair support

## What was wrong

After a named-family combining-pair miss, nominal base coverage could win
without searching installed fonts for a whole pair or direct canonical
composite. Phase 707 fixed named pairs, not this installed path. Baseline
configured real CLI passes only **4/15** independently specified cases.

## What changed

Phase 718 searches the requested primary, loaded and remaining discovered
installed faces for the same isolated base + one nonzero-CCC mark before
nominal fallback. Named pair support wins first, installed discovery order
and the 24 valid-face cap remain, and emitted installed glyphs retain their
existing stable owners. This adopts CSS Fonts' optional installed combining-
cluster policy within the engine's existing discovered set, not a new
system-wide discovery mechanism or general grapheme matcher.

## Verification

`make suite SUITE=tests/suites/718-installed-combining-pairs.cpp` compares
explicit expected face runs with fontTools/NFC/HarfBuzz glyphs, advances,
offsets, clusters and sentinels, plus primary/lazy/cap/ownership/layout checks:
**626 normal + 626 canonical ASan/UBSan checks pass**, no sanitizer report.
`python3 tests/font/718-build-cli-fixture.py` then
`python3 tests/font/718-check-installed-pair-render.py` exercises the configured
real HTML/CSS/layout/paint/PNG CLI with known square ink and raised-mark area:
**4/15 → 15/15**.
See [Phase 718](../phases/718-installed-combining-pair-fallback.md) for pinned
versions, reproduction, final results and controlled cost measurements.

## Still open

Complete UAX #29/multi-mark and general normalization-aware matching,
composite-member aggregation, installed matching for larger clusters, wider
discovery/loading policy and script/emoji shaping remain open under
[task 656](../tasks/656-general-family-list-fallback.md).
