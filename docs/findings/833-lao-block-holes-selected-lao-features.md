# Finding 833: 45 unassigned Lao block values select Lao-only features

Pristine main `471467b7c` labels all U+0E80..0EFF strong Lao. Unicode 17
Script=Lao contains **83** scalars in **11** exact ranges; the other **45**
values are unassigned. Between Latin or unlike strong neighbors they
incorrectly force a Lao OpenType plan.

Phase 833 replaces only the Lao predicate, preserving actual Lao characters,
existing preprocessing/mark behavior and contextual Common/Inherited
handling. Independently versioned Node/fontTools inventories and explicit
HarfBuzz runs define **303** contracts, including every negative in four
contexts, all positives and named/installed matching controls. Native exact
shaping rows and configured unmodified CLI known-ink checks are used.
Baseline/green and broader validation results are pending.

Reproduction and measurements: [Phase 833](../phases/833-lao-script-identity.md).
General ScriptExtensions, wider matching, shaping completeness, reference
browser parity and discovery/loading remain separate work.
