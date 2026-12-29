# Phase 1580: lineCap, lineJoin and miterLimit on both context prototypes

## What was wrong

Each context carried its own `lineCap`, `lineJoin` and `miterLimit`
accessors from the renderer's bridge, capturing its context, with
none on either prototype. The string setters coerced with the
engine's plain `to_string`: the Web IDL DOMString conversion never
ran as a protocol, so `@@toPrimitive("string")`, `toString` and
`valueOf` were not consulted in order, a Symbol silently became the
string `"Symbol()"` and was ignored rather than throwing, authored
conversion exceptions did not happen as Chromium's, a non-function
`@@toPrimitive` did not throw its message, and a bad or
cross-interface receiver read or wrote the captured context instead
of throwing `Illegal invocation`. The numeric setter was worse: it
used plain `to_number`, so objects were not converted by the
number-hint protocol at all, a BigInt became `1`, a Symbol was
silently ignored, and a finite value above `FLT_MAX` narrowed to
`Infinity` instead of saturating. The exact enum validation, the
finite-positive admission test and the native storage already
matched Chromium; only the placement, the brand checks, the
conversions and the float narrowing were wrong.

## What changed

Both context prototypes expose shared receiver-checked accessor
pairs for `lineCap`, `lineJoin` and `miterLimit` (`get` length 0,
`set` length 1; enumerable and configurable; no own `prototype` on
either half; neither is a constructor); association erases the
legacy own accessors for both interfaces. The brand check comes
first for both halves: a bad or cross-interface receiver throws
`Illegal invocation` before any conversion is attempted, so a
throwing conversion method on a bad receiver never runs.

`lineCap` and `lineJoin` convert their values as DOMStrings
(string hint) with their own prefixes (`Failed to set the
'lineCap' property on '<Iface>': `, likewise `lineJoin`), the
operation realm's traced TypeError prototype, and retention of the
previous value on any failure — the machinery Phases 1456 and 1544
landed for `direction`, `textAlign` and `textBaseline`, now shared
again. Only the exact enum strings are then assigned
(`butt`/`round`/`square`; `miter`/`round`/`bevel`); anything else
is ignored and retains the previous value.

`miterLimit` converts its value as an unrestricted double (number
hint: `@@toPrimitive("number")`, then `valueOf`, then `toString`)
with its own prefix and the same traced operation-realm errors.
A non-finite or non-positive result is ignored and the previous
value retained. An accepted finite positive value is narrowed to
the stored float with saturation at `FLT_MAX`, as in Blink, so
readback is the float's (`0.1` reads `0.10000000149011612`), an
overflowing finite double reads `3.4028234663852886e+38`, and a
tiny positive double such as `5e-324` is accepted and underflows
to the stored float `0`.

There is no document-lifetime rejection, like `direction` and
`textAlign`: a removed frame's retained contexts still take all
three properties, invalid values retain the then-current value,
and conversions (and their Symbol throws) still run there. Native
storage is unchanged (the `std::string` fields and the float, all
saved and restored with state and reset to
`butt`/`miter`/`10` by `reset()` and by canvas resize), so accepted
values, `save`/`restore`, `reset`, resize and stroke rendering did
not move. The renderer's standalone bridge keeps its own
accessors, erased at association as before.

## Verification

Main was `d8a47738db073ec0d9199d562695ee57d0c1c514`. Save its binary,
then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1580-both-contexts-line-cap-join-miter.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1580.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **386 readings, 213 mended, 0
LOST and 0 wrong** — every descriptor, brand, enum, numeric,
conversion, message, realm, storage and lifetime reading matches.
A separate navigation page checks saved and local setters both
apply after frame navigation on both interfaces. The C++ suite
tests the descriptor and function shapes, brand checks on both
halves of all three properties with zero conversions attempted,
the enum tables against retained sentinels, the numeric table
(including float-saturation and tiny-positive underflow), the
conversion tables (string hint for the enums, number hint for
`miterLimit`, authored exception identity, exact messages and
realms), save/restore, `reset` and resize clearing, prototype
shadowing/deletion/replacement for all three properties with saved
accessors still operating, foreign-realm receivers, a removed
frame, and GC.

Predecessors in the same trial: Phase 1544's predecessor pages and
the older canvas pages are exact or unchanged with 0 LOST,
including Phases 1526, 1484, 1456, 1424, 1401, 1359 and 1345; the
1019 metrics page's answers are identical to main (its 184 wrong
readings against this Chromium are pre-existing on main). The new
line-style pixel page is exact against Chromium (0 browser
differences; 35040 pixels mended vs main: the three 60×60
conversion blocks in each half, plus the accepted-state bars those
conversions now produce), and the historic pixel pages are
pixel-identical to main apart from the pre-existing 1359/1345/1318
browser differences (40/32/114 pixels, unchanged from main).

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1580.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignment cycles across both interfaces (valid and
invalid enum strings, `toString` and `@@toPrimitive` objects,
numeric strings/objects, and caught Symbol throws on both a
string property and the numeric one), candidate measured main
median 0.272806s, byte-identical main-copy 0.272653s (−0.06%),
candidate 2.641634s (+868.32%). Median RSS was 40316 KiB for each;
every checksum was 80000.

The headline is dominated by work main did not do: it never ran
either conversion protocol and never threw for a Symbol, so the
candidate's `@@toPrimitive`/`toString`/`valueOf` callbacks and
exception construction there are new work of the kind Chromium
performs; a plain valid assignment is one brand check, one
conversion, one comparison and (for `miterLimit`) one saturating
narrowing. The increase buys receiver validation and Blink
conversion; this is not a claim of zero overhead.

## Still open

A discarded document's untouched `lineCap`/`lineJoin`/`miterLimit`
reads still answer with retained values where Chromium answers
with the reset defaults (`butt`/`miter`/`10`) — the broader discard
semantics Phases 1484, 1526 and 1544 noted for other members; and
other context members remain open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
