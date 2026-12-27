# Finding 1424: globalAlpha kept its own accessor

## Wrong

`globalAlpha` was a legacy own accessor per context, capturing its context,
with none on either prototype. Its setter coerced through a plain number
switch: objects read as 0 without calling `valueOf`, Symbol silently became
0, BigInt was accepted numerically, authored conversion exceptions were
swallowed, and `undefined` stored 0. Storage was float, so `0.1` read back
`0.10000000149011612`, `5e-324` read back `0`, and values Chromium retains
the previous alpha for were accepted or dropped differently. Phases 1359
and 1401 left "`globalAlpha` semantics" open in so many words.

## Change

[Phase 1424](../phases/1424-both-contexts-global-alpha.md) puts one shared
receiver-checked accessor pair on both context prototypes and erases the
legacy own accessor at association. Both halves brand-check before anything
else. The setter converts as an unrestricted double (Phase 1345's item
conversion with the `Failed to set the 'globalAlpha' property on '...': `
prefix and the operation realm's traced TypeError prototype), retains the
previous alpha on any failure, ignores a non-finite or out-of-range
result, and stores accepted values as doubles for exact readback. There is
no document-lifetime rejection.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1424.py --main MAIN_BINARY
--candidate build/litebird` reports 164 readings, 96 mended, 0 LOST and 0
wrong; Phase 1401's `reset` page, Phase 1359's `lineDashOffset` page and
the other predecessors are exact or unchanged, and the alpha pixel page is
exact against Chromium with 30720 pixels mended vs main. The C++ suite is
`make -j2 suite SUITE=tests/suites/1424-both-contexts-global-alpha.cpp`.

## Open

`direction` and `font` keep the same own-accessor conversion defects,
`save`/`restore` are still not prototype members, and other canvas members
remain open, so the
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
stays open.
