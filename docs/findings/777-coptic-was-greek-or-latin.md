# Finding 777: Coptic was Greek or Latin

## What was wrong

There was no `copt` itemizer tag. The old Coptic letters in U+03E2..03EF were
classified Greek and the main block Common/Latin. A font's Coptic-specific
features were bypassed, and Coptic starter/mark matching could split despite a
later complete named/installed face. On pristine main `cff89a38`, the focused
suite fails check 7 and independent configured CLI passes only **9/153**.

## What changed

Phase 777 gives all **137** Unicode 17 Script=Coptic scalars an internal
`copt` identity using exactly three ranges before the old Greek approximation.
This removes fourteen documented Coptic false positives, retaining Inherited
handling, Greek's actual repertoire and unrelated script behavior. Generic
OpenType shaping, font matching/style/range/source/member policy, normalization,
limits, owners and original UTF-8 byte-cluster machinery are unchanged.

## Verification

The generator independently enumerates Unicode 17, cross-checks fontTools and
emits three deterministic Ahem-derived faces plus **153** HarfBuzz contracts:
137 Coptic-only feature witnesses, all three mark named/installed matches, six
neighbor controls and four ordinary/Inherited-script cases. Distinct face
metrics, glyphs, anchors and advances prevent coverage-only false passes.
The real CLI entry point improves **9/153 → 153/153**, with predicted solid
ink/area checked by an independent PNG decoder. Focused **5589 normal +
5589 canonical ASan/UBSan checks** pass with no report.

Full **788-suite** regressions pass, existing pixels are strictly unchanged
across **118** pages, and isolated full fuzzing has no findings. Commands,
main/copy/current costs and further results are in
[Phase 777](../phases/777-coptic-script-itemization.md).

## Still open

The other 36 non-Greek false positives in the old Greek blocks, general Unicode
Script/ScriptExtensions, full grapheme matching, cross-member aggregation,
platform discovery/loading and universal real-font parity remain open under
task 656 and the roadmap.
