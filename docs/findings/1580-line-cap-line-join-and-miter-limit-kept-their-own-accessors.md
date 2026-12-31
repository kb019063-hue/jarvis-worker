# Finding 1580: lineCap, lineJoin and miterLimit kept their own accessors

## Wrong

`lineCap`, `lineJoin` and `miterLimit` were legacy own accessors
per context, capturing its context, with none on either prototype.
The string setters coerced with the engine's plain `to_string`:
the Web IDL DOMString conversion never ran as a protocol
(`@@toPrimitive`/`toString`/`valueOf` in order, string hint), a
Symbol silently became `"Symbol()"` and was ignored instead of
throwing, and a bad or cross-interface receiver operated on the
captured context instead of throwing `Illegal invocation`. The
numeric setter used plain `to_number`: objects were not converted
by the number-hint protocol, a BigInt became `1`, a Symbol was
silently ignored instead of throwing, and a finite value above
`FLT_MAX` narrowed to `Infinity` instead of saturating. Accepted
enum values and the finite-positive admission test already matched
Chromium; only the placement, the brand checks, the conversions
and the narrowing were wrong.

## Change

[Phase 1580](../phases/1580-both-contexts-line-cap-join-miter.md)
puts shared receiver-checked accessor pairs for all three
properties on both context prototypes and erases the legacy own
accessors at association. Both halves brand-check before anything
else (no conversion is attempted on a bad receiver). `lineCap`
and `lineJoin` convert as DOMStrings with their own
`Failed to set the '<property>' property on '...': ` prefixes and
assign only their exact enum strings. `miterLimit` converts as an
unrestricted double with the number hint, ignores non-finite and
non-positive results, and narrows accepted values to float with
saturation at `FLT_MAX` (a tiny positive double underflows to the
stored float `0`). All failures retain the previous value and
carry the operation realm's traced TypeError prototype. There is
no document-lifetime rejection: a removed frame's retained
contexts still take all three properties, like `direction`.
Native storage, save/restore, `reset`, resize and stroke rendering
are unchanged.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1580.py --main MAIN_BINARY
--candidate build/litebird` reports 386 readings, 213 mended, 0 LOST
and 0 wrong; the predecessor canvas pages are exact or unchanged
with 0 LOST, and the 1019 metrics page's answers are identical to
main. The line-style pixel page is exact against Chromium (0
browser differences; 35040 pixels mended vs main), and the historic
pixel pages are pixel-identical to main apart from pre-existing
differences. The C++ suite
`tests/suites/1580-both-contexts-line-cap-join-miter.cpp` passes.
