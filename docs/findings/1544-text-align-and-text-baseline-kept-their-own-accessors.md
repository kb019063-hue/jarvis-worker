# Finding 1544: textAlign and textBaseline kept their own accessors

## Wrong

`textAlign` and `textBaseline` were legacy own accessors per
context, capturing its context, with none on either prototype.
Their setters coerced with the engine's plain `to_string`: the Web
IDL DOMString conversion never ran as a protocol
(`@@toPrimitive`/`toString`/`valueOf` in order, string hint), a
Symbol silently became `"Symbol()"` and was ignored instead of
throwing, authored conversion exceptions never happened, a
non-function `@@toPrimitive` did not throw, and a bad or
cross-interface receiver operated on the captured context instead
of throwing `Illegal invocation`. Accepted values and retained-value
behaviour already matched Chromium; only the placement, the brand
check and the conversion were wrong. Phase 417 left both properties
on the bridge.

## Change

[Phase 1544](../phases/1544-both-contexts-text-align-baseline.md)
puts shared receiver-checked accessor pairs for both properties on
both context prototypes and erases the legacy own accessors at
association. Both halves brand-check before anything else (no
conversion is attempted on a bad receiver). Each setter converts as
a DOMString with its own `Failed to set the '<property>' property
on '...': ` prefix and the operation realm's traced TypeError
prototype, retains the previous value on any failure, and assigns
only the exact enum strings. There is no document-lifetime
rejection: a removed frame's retained contexts still take both
properties, like `direction`. Native storage, save/restore,
`reset`, resize and `measureText` behaviour are unchanged.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1544.py --main MAIN_BINARY
--candidate build/litebird` reports 157 readings, 69 mended, 0 LOST
and 0 wrong; Phase 1526's `save`/`restore` page, Phase 1484's
`font` page, Phase 1456's `direction` page, Phase 1424's
`globalAlpha` page, Phase 1401's `reset` page, Phase 1359's
`lineDashOffset` page and Phase 1345's `setLineDash` page are exact
or unchanged with 0 LOST, and the 1019 metrics page's answers are
identical to main. The text-align pixel page is exact against
Chromium (0 browser differences; 7200 pixels mended vs main), and
the historic pixel pages are pixel-identical to main apart from
pre-existing differences. The C++ suite
`tests/suites/1544-both-contexts-text-align-baseline.cpp` passes.
