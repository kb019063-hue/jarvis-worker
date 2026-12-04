# Finding 734: a second mark disabled font cluster matching

## What was wrong

The isolated font matcher accepted exactly a base and one nonzero-CCC mark.
A second mark disabled that path, even when one later named or installed font
covered the entire run, or its single NFC equivalent. A base-only face could
therefore split a multi-mark cluster. Pristine main `10aba3e6` passes only
**2/26** independently specified configured CLI cases; the new focused suite
fails on the first literal multi-mark case (check 32).

## What changed

Phase 734 recognizes an isolated starter plus 1–31 nonzero-CCC marks of the
same itemized script. It matches the whole candidate atomically: all original
scalars must be supported and range-eligible in one selected member, or its
single NFC scalar must be. Named style/weight and family order precede optional
installed search. Original byte clusters, literal shaping, synthetic slant,
retained owners, lazy source behavior and installed discovery limits survive.
The 32-scalar input and normalization bounds fail closed, with no prefix match.
Selectors, joins, CCC-zero marks and general UAX #29 segmentation are not added.

## Verification

The independent fontTools/Unicode/HarfBuzz generator records **583** canonical
multi-mark spellings plus **26** expected face-and-glyph runs. It uses actual
cmap and metrics, GPOS mark-to-base/mark-to-mark positioning, canonical-order
permutations, singleton aliases and deterministic Ahem-derived outlines.
The canonical own-suite ASan/UBSan run passes **4019 checks**, no report.
The focused suite range-gates each inventory result to its independently
expected NFC scalar. The configured real CLI measures expected black-pixel
area and ink extent using the independent PNG reader. HarfBuzz shapes chosen
runs; it does not decide CSS fallback. Configured CLI improves **2/26 → 26/26**; normal checks also pass **4019**.
Full **757-suite** regressions pass, strict existing pixels are identical on
**116** pages, and isolated fuzzing (including network) has no findings. Two
31-repeat rotating main/copy/current cost runs are disclosed, including the
first ordinary-text +3.8% median and repeat +1.1%; no speedup is claimed.
Full reproduction and controlled costs are recorded in [Phase 734](../phases/734-isolated-multimark-font-fallback.md).

## Still open

General UAX #29 and CCC-zero/script-specific matching, runs over 32 input
scalars, cross-member aggregation and larger installed-cluster coverage,
platform discovery/loading policy and broader shaping remain under
[task 656](../tasks/656-general-family-list-fallback.md). Nominal cmap coverage
alone is not sufficient for every script's shaping requirements.
