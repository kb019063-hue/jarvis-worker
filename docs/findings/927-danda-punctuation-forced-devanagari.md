# Finding 927: shared danda punctuation forced a Devanagari plan

The whole U+0900..097F block is classified Dev2 after an Inherited override.
Unicode17 Script assigns U+0964/U+0965 to Common, not Devanagari. As a result
Latin/Greek surrounding text does not supply their contextual plan. This is
not a claim they never belong in a Devanagari run: equal Devanagari neighbors
should still retain Dev2, and their Script_Extensions contain several Indic
scripts. Full ScriptExtensions resolution is not implemented by this repair.

Exhaustive independent Node/fontTools inventories specify all164 strong
Devanagari scalars and the six non-Devanagari core values. HarfBuzz contracts
cover the strong repertoire, both danda in nine contexts, all four inherited
marks in Latin/Devanagari contexts, and existing named/installed matching.

Baseline native fails check4116, first Latin U+0964 contract; real CLI
**179/195**, exactly16 danda failures. The initial rich font also exposes
ten pre-existing Dev2 nukta-normalization mismatches; their independent
diagnostic remains red, separately recorded in
[task927](../tasks/927-devanagari-nukta-normalization.md). A separate nominal
font without nukta coverage isolates those ten scalar script-plan guards.
Production `3ca1f64` changes only the core predicate: **179/195 →195/195**
CLI and **5209 native checks** pass; exactly16 danda contexts repaired.
Canonical own **5209 ASan/UBSan checks** pass with no report, exclusively
after push. All **890 native suites**, broad conformance/differentials, strict
**119-page** pixels and exclusive full fuzz pass. All **24** earlier font CLI controls pass. Two exclusive31-repetition cost
runs preserve nine invariant RGBA rows; first-run slower controls (up to3.4%)
do not reproduce in the second, but are recorded without a speedup or
zero-overhead claim. The documentation-conflict main refresh passes **895 suites**, same-main
**179/195 →195/195**, strict119-page pixels, canonical own5209 sanitizer
checks and exclusive fuzz again. Third31-repetition costs and build sizes
are recorded in the phase, with no optimization claim. Bounded task complete. See
[Phase 927](../phases/927-devanagari-script-itemization.md) for dependencies,
commands, limits and completion status. Complex Indic syllable reordering,
general ScriptExtensions and cluster matching remain open.
