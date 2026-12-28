# Finding 1456: direction kept its own accessor

## Wrong

`direction` was a legacy own accessor per context, capturing its
context, with none on either prototype. Its setter was a plain string
switch over an already-coerced value: the Web IDL DOMString conversion
never ran, so `@@toPrimitive`/`toString`/`valueOf` were never called, a
Symbol silently became `"Symbol()"` and was ignored instead of
throwing, authored conversion exceptions never happened, and a bad or
cross-interface receiver operated on the captured context instead of
throwing `Illegal invocation`. Accepted values and retained-value
behaviour already matched Chromium; only the placement, the brand
check and the conversion were wrong. Phases 1359, 1401 and 1424 left
"`direction` semantics" open in so many words.

## Change

[Phase 1456](../phases/1456-both-contexts-direction.md) puts one shared
receiver-checked accessor pair on both context prototypes and erases
the legacy own accessor at association. Both halves brand-check before
anything else (no conversion is attempted on a bad receiver). The
setter converts as a DOMString with the string hint — `@@toPrimitive`,
else `toString` then `valueOf`, skipping non-functions — with the
`Failed to set the 'direction' property on '...': ` prefix and the
operation realm's traced TypeError prototype, retains the previous
value on any failure, and assigns only the exact `"ltr"`/`"rtl"`/
`"inherit"` strings. There is no document-lifetime rejection. Native
storage, save/restore, `reset` and resize behaviour are unchanged. The
same change repairs the object description in the shared
non-function-`@@toPrimitive` message (V8's `#<CtorName>` /
`[object Tag]` / function-source rule, no getter invoked), which the
dash conversion also emits.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1456.py --main MAIN_BINARY
--candidate build/litebird` reports 160 readings, 60 mended, 0 LOST and
0 wrong; Phase 1424's `globalAlpha` page, Phase 1401's `reset` page,
Phase 1359's `lineDashOffset` page and Phase 1345's `setLineDash` page
are exact or unchanged with 0 LOST, and the 1019 metrics page's answers
are identical to main. The direction pixel page is exact against
Chromium (0 browser differences; 7200 pixels mended vs main), and the
historic pixel pages are pixel-identical to main. The C++ suite
`tests/suites/1456-both-contexts-direction.cpp` passes.
