# A CSSOM rewrite after restoring style keeps the rounded integer

**Done in Phase 1599** ([phase](../phases/1599-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md),
[finding](../findings/1599-the-style-wrapper-kept-a-block-the-attribute-had-lost.md)): the three
disagreements of the control, and the fourth of its no-read branch, are gone. The cause was the
style wrapper's cached block, not the same-value write alone, and both are changed there.

**Done in #1632** (no phase, no finding: a document-only strike): nothing was left open of the
row, so the strike of its table row is the whole of #1632, with the residual above re-measured
on `origin/main` and its task file's clause struck.

~~**Still open:**~~ after removing/restoring a serialized style attribute,
reassigning the original precise integer calculation through CSSOM can keep
the rounded public value rather than restore the authored integer. The engine
now agrees with Chromium 158 on all 13 of the control page's answers (re-run
on 29 December 2026 on `origin/main`, three of them the open ones, each
`1234570` where the browser reads `1234567`), so the residual this row
recorded is answered.

Found while integrating Phase 1533 with Phase 1473's style-precision hooks.
It is already present on `main` `deec6231c`, without reading or writing any
ARIA IDL property. The independent page
`tests/computed/1533-style-precision-control.{html,js}` asks Chromium 158.0.0
13 questions: main and the Phase 1533 implementation both differ on the same
3, with 0 mended and 0 LOST. A read-before-write twin shows the wrong answer
**before** the ordinary ARIA content-attribute write; it is not caused by ARIA
reflection or its native weak-reference invalidation.

The sequence is:

1. Assign `e.style.zIndex = 'calc(1234567)'` and save `e.getAttribute('style')`.
   Public serialization rounds to `calc(1.23457e+06)` but computed z-index is
   correctly `1234567`.
2. Write the same style attribute, then that text plus a space: same-value
   writes preserve precision; changed text correctly computes `1234570`.
3. Assign the precise CSSOM value again, remove the style attribute, then
   restore the saved public text. Computed z-index is correctly `1234570`.
4. Assign `e.style.zIndex = 'calc(1234567)'` again. Chromium restores
   `1234567`; the engine keeps `1234570`, including before any further
   attribute mutation.

The suspected place is the CSSOM same-public-spelling fast path after the
attribute-backed state has been removed/rebuilt. That is a starting point,
not a proved diagnosis. Preserve Phase 1473's correct same-value content
attribute behavior while fixing it.

## Files

`src/js/DomStyleBindings.cpp`, `include/litebird/dom/Element.hpp`,
`src/dom/Node.cpp`; the independent control page above.

## Described in

[Phase 1533](../phases/1533-element-controls-reference-array.md), landing-return
integration verification; [Phase 1473](../phases/1473-large-integer-calculations-keep-their-value.md); [Phase 1599](../phases/1599-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md).

## Note

No fix is included in Phase 1533 (the fix is Phase 1599). The control is retained and its disagreements
are disclosed, not excluded or recorded as a new browser answer. The controls
reflection suite uses a fresh precise declaration for its separate ARIA/style
independence check, so it does not silently make this unrelated main fault a
condition for adding the ARIA API.
