# Finding 825: the Thai block makes baht and unassigned values strong Thai

Pristine main `34de5425a` assigns strong Thai script to U+0E00..0E7F.
Unicode 17 Script=Thai has **86** scalars in U+0E01..0E3A and
U+0E40..0E5B; the other **42** are Common U+0E3F (baht sign) and **41**
unassigned holes. These values incorrectly force a Thai OpenType plan
between Latin letters or unlike strong neighbors.

Phase 825 replaces only the Thai predicate with exact Unicode 17 identity.
It preserves contextual Common/Inherited handling and all actual Thai
characters. Independently versioned Node/fontTools inventories and explicit
HarfBuzz runs define **292** contracts, including every negative in four
contexts and positive/matching controls. Native exact shaping rows and
configured unmodified CLI known-ink checks are used. Pristine CLI **166/292
→ 292/292**, native baseline check **4275** at U+0E00; repaired **10604 normal
+ 10604 canonical ASan/UBSan checks**, no report, pass on `6b7dcbb1c`.
Full **826-suite** regressions, strict **119-page** RGBA comparison and
fuzzing pass. All seventeen earlier font CLI checks pass; isolated
main/copy/current costs are recorded without a speedup or memory-saving claim.

Reproduction and measurements: [Phase 825](../phases/825-thai-script-identity.md).
General ScriptExtensions, wider matching, Thai shaping completeness,
reference-browser parity and discovery/loading remain separate work.
