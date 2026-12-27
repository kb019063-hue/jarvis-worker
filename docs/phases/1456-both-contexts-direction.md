# Phase 1456: direction on both context prototypes

## What was wrong

Each context carried its own `direction` accessor from the renderer's
bridge, capturing its context, with none on either prototype. The getter
worked, but the setter was a plain string switch over an already-coerced
value: it never ran the Web IDL DOMString conversion, so
`@@toPrimitive("string")`, `toString` and `valueOf` were never called;
a Symbol silently became the string `"Symbol()"` and was ignored rather
than throwing; authored conversion exceptions never happened; and a bad
or cross-interface receiver read or wrote the captured context instead of
throwing `Illegal invocation`. Phases 1359, 1401 and 1424 left
"`direction` semantics" open in so many words; `font` keeps the same
placement.

## What changed

Both context prototypes expose one shared receiver-checked `direction`
accessor pair (`get direction`, length 0; `set direction`, length 1;
enumerable and configurable; no own `prototype`; neither is a
constructor); association erases the legacy own accessor. The brand
check comes first for both halves: a bad or cross-interface receiver
throws `Illegal invocation` before any conversion is attempted, so a
throwing `toString` on a bad receiver never runs. The setter converts
its value as a DOMString (string hint): `@@toPrimitive("string")` when
present and non-nullish, else `toString` then `valueOf`, skipping
non-functions — with this property's prefix,
`Failed to set the 'direction' property on '<Iface>': `, an object
result `Cannot convert object to primitive value`, an unwrapped Symbol
`Cannot convert a Symbol value to a string`, and a non-function
`@@toPrimitive` the V8-shaped message naming the value and the object
it came from. Authored exceptions propagate unchanged, and every
failure retains the previous direction. Only the exact strings
`"ltr"`, `"rtl"` and `"inherit"` are then assigned; anything else —
`"LTR"`, `" ltr "`, `4`, `null`, `undefined`, `true`, `1n`,
two-element arrays — is ignored and retains the previous value. Native
storage is unchanged (the `std::string` field, saved/restored with
state, reset to `"inherit"` by `reset()` and by canvas resize), so
accepted values, `save`/`restore`, `reset`, resize and `measureText`
behaviour did not move. Errors carry the operation realm's traced
TypeError prototype, so a saved accessor keeps working after its realm
ends; and there is no document-lifetime rejection — a removed frame's
retained contexts still take a direction, like `globalAlpha`. The
renderer's standalone bridge keeps its own accessor, erased at
association as before.

One collateral repair rides along, unavoidable to match Chromium here:
the object description inside the non-function `@@toPrimitive` message,
which the shared dash conversion also emits. V8 prints a function by
its source, `#<CtorName>` when the object's chain `toString` is this
realm's `Object.prototype.toString`, and otherwise the result of that
intrinsic applied to the object (`[object Array]`, `[object RegExp]`,
`[object Object]` for an own-`toString` object, …) — with no getter
ever invoked. Both conversion helpers now share that description;
previously every object read `#<Object>` or `[object Object]`
regardless.

## Verification

Main was `a4901199f6f1994bf0983920288304571934b96f`. Save its binary,
then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1456-both-contexts-direction.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1456.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **160 readings, 60 mended, 0 LOST
and 0 wrong** — every shape, brand, conversion, message, realm, storage
and lifetime reading matches. A separate navigation page checks saved
and local setters both apply after frame removal on both interfaces.
The C++ suite tests the descriptor and function shapes, brand checks
on both halves with zero conversions attempted, the conversion table
against a retained sentinel, exact error messages and realms, authored
exception identity, the string hint, the object-description shapes
(plain, own-`toString`, array, function), prototype
shadowing/deletion/replacement with saved accessors still operating,
save/restore, resize and `reset` clearing, foreign-realm receivers, a
removed frame, and GC.

Predecessors in the same trial: Phase 1424's 164-reading `globalAlpha`
page, Phase 1401's 78-reading `reset` page, Phase 1359's 153-reading
`lineDashOffset` page, Phase 1345's 270-reading `setLineDash` page and
the path pages are exact or unchanged with 0 LOST; the 1019 metrics
page's answers are identical to main (its 184 wrong readings against
this Chromium are pre-existing on main). The new direction pixel page
is exact against Chromium (0 browser differences; 7200 pixels mended
vs main: the 60×60 block a `@@toPrimitive` paints during the failed
conversion, which main never ran), and the historic pixel pages
(`1424-global-alpha-pixels`, `1401-canvas-reset-pixels`,
`1359-line-dash-offset-pixels`, `1345-set-line-dash-pixels`,
`1318-native-pixels`, `1169-path-pixels`) are pixel-identical to main.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1456.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignment cycles across both interfaces (valid strings,
invalid strings, numbers, null, `toString` and `@@toPrimitive` objects,
and caught Symbol throws), candidate measured main median 0.113941s,
byte-identical main-copy 0.112057s (−1.65%), candidate 1.175727s
(+931.87%). Median RSS was 38372 KiB for each; every checksum was
80000.

The headline is dominated by work main did not do: it never ran a
conversion and never threw for a Symbol, so the candidate's
`@@toPrimitive`/`toString` callbacks and exception construction there
are new work of the kind Chromium performs; a plain valid assignment
is one brand check and a string compare. The increase buys receiver
validation and Blink conversion; this is not a claim of zero overhead.

## Still open

`font` keeps its own legacy accessor with the same placement and
conversion defects (probed during Phase 1401, deliberately unchanged);
`save`/`restore` prototype placement and other context members remain
open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
