# Finding 788: Greek block holes selected Greek shaping features

**Cause.** The Greek core blocks were treated as scripts. After Coptic's
separation in Phase 777, four Common characters and 32 unassigned scalars
still received `grek` instead of the existing contextual Common treatment.
A font with Greek-only substitutions exposes incorrect glyphs, widths and ink
between Latin letters, and in both Greek–Latin and Latin–Greek contexts.

**Repair.** Exact Unicode 17 Script=Greek core ranges replace the two block
ranges, preserving all 518 Greek characters, the 137-character Coptic
predicate and existing Inherited/Common resolution. Matching and loading
policy do not change. No ScriptExtensions support is claimed.

**Independent evidence.** Node property enumeration and fontTools agree on
the positive inventory and all 36 negatives. HarfBuzz shapes explicit runs in
Ahem-derived script-only witness fonts, including every Greek character,
every negative in four contexts, all three Greek-mark named/installed cases
and ordinary/Inherited controls. Baseline configured real CLI ink/area is
**564/672**, with exactly 108 Latin/mixed negative contexts failing. The
focused suite fails check **18880** at U+0374 before the change and passes
**24262 normal + 24262 canonical ASan/UBSan checks**, no report, afterward.
Configured CLI improves **564/672 → 672/672**. See the [phase write-up](../phases/788-greek-core-script-identity.md)
for commands, full gates, costs and limitations. All **796 engine suites** and
required conformance/differential/fuzz gates pass; strict **119-page** RGBA
comparison changes **zero pixels**.
