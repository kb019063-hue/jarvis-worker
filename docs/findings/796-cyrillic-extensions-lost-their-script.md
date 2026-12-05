# Finding 796: Cyrillic extensions lost their shaping script

**Cause.** The script itemizer recognized only three Cyrillic block spans.
Of Unicode 17's 508 Cyrillic scalars, 78 lacked a strong Cyrillic identity.
They became Latin, contextual Common, or—in the case of FE2E/FE2F—Inherited.
Script-only features and whole-font starter/mark matching could then choose
the wrong plan or split the matching unit. Block membership and a generic
combining-half-mark range are not substitutes for Unicode Script identity.

**Bounded repair.** Add the missing exact Cyrillic ranges and narrow only
FE20..FE2F's itemizer rule to its actual Inherited part, FE20..FE2D. Preserve
0485/0486 Inherited behavior and existing matching/loading policy. This does
not implement general ScriptExtensions or broader cluster fallback.

**Independent evidence.** Node and fontTools enumerate all 508 Cyrillic
characters. HarfBuzz explicitly shapes 732 contracts in Ahem-derived
Cyrillic-only feature fonts: all positives, every Cyrillic mark in Latin and
Cyrillic contexts, named/installed matching, 20 neighbors and genuine
Inherited controls. The configured host uses unmodified `src/main.cpp`;
PNG ink/area expectations are not copied from the engine. Baseline CLI
**651/732** and native check **11428** at U+1C80 reproduce the defect; corrected
**26433 normal + 26433 canonical ASan/UBSan checks**, no report, and CLI
**732/732** pass. All **802 engine suites** on final integrated `5fdbd107`,
plus required conformance, differential and fuzz gates pass; strict **119-page** RGBA comparison changes
**zero pixels**. All fourteen earlier font CLI checks pass again on that final
tree. Isolated main/copy/current costs show no meaningful identical-work regression and no
speedup is claimed. See the [phase write-up](../phases/796-cyrillic-script-identity.md)
for commands, results, costs and limitations.
