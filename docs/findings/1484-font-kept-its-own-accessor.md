# Finding 1484: font kept its own accessor

## Wrong

`font` was a legacy own accessor per context, capturing its context,
with none on either prototype. Its setter handed an already-coerced
value to a raw-string parser: the Web IDL DOMString conversion never
ran, a Symbol never threw, authored conversion exceptions never
happened, and a bad or cross-interface receiver operated on the
captured context instead of throwing `Illegal invocation`. The
parser itself also diverged from Chromium in both directions — it
accepted invalid shorthands (`50% 12px serif`, trailing commas,
`!important`, unitless zero sizes), rejected valid ones (size
keywords, system fonts, `oblique <angle>`, scientific notation,
reordered components), echoed the raw assigned string back instead
of the serialised form, resolved relative sizes against a fixed
16px, and capped the parsed size at 1600px internally. Phases 1359,
1401, 1424 and 1456 left "`font` semantics" open in so many words.

## Change

[Phase 1484](../phases/1484-both-contexts-font.md) puts one shared
receiver-checked accessor pair on both context prototypes and
erases the legacy own accessor at association. Both halves
brand-check before anything else. The setter converts as a
DOMString with the `Failed to set the 'font' property on '...': `
prefix and the operation realm's traced TypeError prototype, retains
the previous font on any failure, and then runs a full CSS font
shorthand parse: any-order-once components, oblique-angle and
weight rules, size keywords, absolute units at the CSS constants,
line-height validated and dropped, family serialisation rules,
system fonts to `16px Arial`, the 10000px cap and `%g` formatting.
Relative references follow Chromium per owner kind (connected
computed style, detached 10px with root rem, offscreen % against
0px), resolved lazily by kind. After the owner document is
discarded, an HTML context's `font` reads the default and ignores
sets while the conversion — and its Symbol throw — still runs.
Native storage holds the serialised form; save/restore, `reset`,
resize, `measureText` and rendering are unchanged.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1484.py --main MAIN_BINARY
--candidate build/litebird` reports 368 readings, 239 mended, 0 LOST
and 0 wrong; Phase 1456's `direction` page, Phase 1424's
`globalAlpha` page, Phase 1401's `reset` page, Phase 1359's
`lineDashOffset` page and Phase 1345's `setLineDash` page are exact
or unchanged with 0 LOST, and the 1019 metrics page's answers are
identical to main. The font pixel page is exact against Chromium (0
browser differences; 8860 pixels mended vs main), and the historic
pixel pages are pixel-identical to main apart from pre-existing
differences. The C++ suite
`tests/suites/1484-both-contexts-font.cpp` passes.
