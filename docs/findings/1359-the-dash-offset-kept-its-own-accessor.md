# Finding 1359: the dash offset kept its own accessor

## Wrong

`lineDashOffset` was a legacy own accessor per context, capturing its
context, with none on either prototype. Its setter coerced through a plain
number switch: objects read as 0 without calling `valueOf`, Symbol silently
became 0, BigInt was accepted numerically, authored conversion exceptions
were swallowed, and finite overflow read back as `Infinity`. Phase 1345 left
"`lineDashOffset` semantics" open in so many words.

## Change

[Phase 1359](../phases/1359-both-contexts-set-line-dash-offsets.md) puts one
shared receiver-checked accessor pair on both context prototypes and erases
the legacy own accessor at association. Both halves brand-check before
anything else. The setter converts as an unrestricted double (Phase 1345's
item conversion with the `Failed to set the 'lineDashOffset' property on
'...': ` prefix and the operation realm's traced TypeError prototype),
retains the previous offset on any failure, ignores a non-finite result, and
narrows finite values to float saturating at FLT_MAX. There is no
document-lifetime rejection.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1359.py --main MAIN_BINARY
--candidate build/litebird` reports 153 readings, 82 mended, 0 LOST and 0
wrong; Phase 1345's `setLineDash` page and the other predecessors are exact
or unchanged. The C++ suite is
`make -j2 suite SUITE=tests/suites/1359-both-contexts-set-line-dash-offsets.cpp`.

## Open

`globalAlpha`, `direction` and `font` keep the same own-accessor conversion
defects, offscreen `reset` is still missing, and other canvas members remain
open, so the
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
stays open.
