# Finding 768: Greek script stopped at block boundaries

## What was wrong

The itemizer recognized only U+0370..03FF and U+1F00..1FFF as Greek. Unicode
17 Script=Greek includes another **168 characters in nine ranges**, including
phonetic letters inside the existing Latin approximation and ancient musical
combining marks outside either block. These selected Latin/Common rather than
Greek shaping plans; same-script whole-font fallback for the three musical
marks could split before a following Latin character. On pristine main
`0afa0a57`, independent configured-CLI contracts pass only **20/194**.

## What changed

Phase 768 extends the existing Grek predicate with exactly those nine ranges.
Inherited handling still runs first. The two old block approximations and all
other classifications, font matching algorithms, normalization, loaders,
cache ownership and original-byte cluster plumbing are unchanged.

## Verification

Node Unicode 17 exhaustively inventories Script=Greek, cross-checked with
fontTools. Three deterministic Ahem-derived fonts have distinct face metrics,
mark anchors and Grek-only substitutions. HarfBuzz predicts **194** exact runs:
168 feature witnesses, named/installed matching for all three extension marks,
17 adjacent non-Greek controls, and three ordinary/Inherited/core-Greek controls.
The CLI executes the unmodified application entry point with public font
configuration and compares independently predicted solid ink/area, not a
second rendering of this engine. Exact glyph, position, advance, face and
original UTF-8 cluster rows are checked by the focused suite: **7065 normal
+ 7065 canonical ASan/UBSan checks** pass with no report. Configured CLI
improves **20/194 → 194/194**.

Full **783-suite** regressions pass, strict existing pixels are unchanged
across **118** pages, and isolated full fuzzing has no findings. Commands,
controlled main/copy/current costs and results are in
[Phase 768](../phases/768-greek-out-of-block-itemization.md).

## Still open

This does not replace the approximate script classifier with full Unicode
Script/ScriptExtensions data, correct pre-existing Coptic false positives in
the basic Greek block, or complete script-specific/grapheme fallback. General
itemization, larger/cross-member matching units and discovery/loading remain
open under task 656 and the roadmap. Synthetic witnesses are not universal
real-font shaping parity.
