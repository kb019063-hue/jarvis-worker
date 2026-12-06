# Finding 854: fourteen unassigned values select Thaana-only features

Pristine main `41c47d1c7` labels all U+0780..07BF strong Thaana. Unicode 17
Script=Thaana contains only U+0780..07B1 (**50** scalars). U+07B2..07BF
(**14** values) are unassigned and must not force a Thaana OpenType plan
between Latin or unlike strong neighbors.

Phase 854 changes only the Thaana predicate, preserving actual Thaana and
contextual Common/Inherited behavior. Independently versioned Node/fontTools
inventories and explicit HarfBuzz runs define **134** contracts, including
all positives, each negative in four contexts and named/installed matching
controls. Exact native visual-RTL glyph/advance/offset/font/UTF-8 rows are
checked. CLI known-ink expectations additionally apply independent Python
and Rust bidi oracles to visual cluster order, without reading engine
answers. Pristine CLI **92/134 → 134/134**, native baseline check **2608**
at U+07B2; repaired **4908 normal + 4908 canonical ASan/UBSan checks**,
no report, pass on `549f155e2`. Full **834-suite** regressions, strict
**119-page** RGBA comparison, all nineteen earlier font CLI checks and
fuzzing pass. Two isolated main/copy/current cost trials are recorded,
including an unreproduced named-mark outlier; no speedup or memory-saving
claim.

Reproduction, oracle limits and measurements:
[Phase 854](../phases/854-thaana-script-identity.md).
General ScriptExtensions, bidi coverage, wider fallback/shaping and
reference-browser parity remain separate work.
