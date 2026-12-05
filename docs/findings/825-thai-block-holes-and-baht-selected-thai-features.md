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
configured unmodified CLI known-ink checks are used. Baseline/green and
broader validation results are pending.

Reproduction and measurements: [Phase 825](../phases/825-thai-script-identity.md).
General ScriptExtensions, wider matching, Thai shaping completeness,
reference-browser parity and discovery/loading remain separate work.
