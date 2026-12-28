# Finding 742: zero combining class was mistaken for “not a mark”

## What was wrong

The isolated font-fallback unit accepted only nonzero-CCC marks. CCC governs
canonical ordering; it does not classify Unicode marks. Ordinary Mn/Mc/Me
characters with zero CCC could be split from a base-only named face despite a
later named or installed face supporting the whole unit. Baseline main
`f29b3d4e` passes **2/26** configured CLI contracts; the focused suite fails
on the first enclosing-mark case, check 40.

## What changed

Phase 742 reuses the existing Unicode 17 Mn/Mc/Me continuation ranges, with
their non-mark extras, default ignorables, selectors and join controls excluded.
The existing bounded matcher now includes ordinary CCC-zero marks, including
spacing and enclosing marks, with unchanged style/range/order, full physical
member coverage, installed discovery limits, owners and original byte clusters.
Literal input still goes to the selected shaper; spacing advances are not
zeroed merely because the character counts as a mark during font selection.
No new table, allocation or cache is added.

## Verification

The independent fontTools/Python-Unicode/Node property inventory contains
**141** CCC-zero marks from representative scripts. It checks selected-face
coverage in named and installed paths, not universal script shaping parity.
**26** explicit fontTools/HarfBuzz expected runs check glyphs, positions,
advances and original byte clusters, including nonzero spacing-mark advances.
The focused suite passes **3909 normal + 3909 canonical ASan/UBSan checks**,
no report; configured CLI improves **2/26 → 26/26**.
Configured real CLI solid area/ink extent is predicted independently and read
back by the independent PNG reader. HarfBuzz shapes the chosen run, not CSS
family fallback. Full **759-suite** regressions pass; strict existing pixels
are identical across **116** pages, and isolated fuzzing has no findings.
The isolated 31-repeat main/copy/current measurements disclose copy drift and
changed-work cases, without a speedup claim. Full gates and costs are in
[Phase 742](../phases/742-ccc-zero-marks-in-font-fallback.md).

## Still open

General UAX #29, Indic conjuncts and wider script-specific shaping, cross-script
and over-bound units, cross-member aggregation, broader platform discovery and
loading remain open under [task 656](../tasks/656-general-family-list-fallback.md).
This is bounded ordinary-mark matching, not complete grapheme font fallback.
