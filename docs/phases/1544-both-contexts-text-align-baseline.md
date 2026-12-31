# Phase 1544: textAlign and textBaseline on both context prototypes

## What was wrong

Each context carried its own `textAlign` and `textBaseline`
accessors from the renderer's bridge, capturing its context, with
none on either prototype. The setters coerced with the engine's
plain `to_string`: the Web IDL DOMString conversion never ran as a
protocol, so `@@toPrimitive("string")`, `toString` and `valueOf`
were not consulted in order, a Symbol silently became the string
`"Symbol()"` and was ignored rather than throwing, authored
conversion exceptions never happened, a non-function
`@@toPrimitive` did not throw its message, and a bad or
cross-interface receiver read or wrote the captured context instead
of throwing `Illegal invocation`. The enum validation itself (exact
strings only, retained otherwise) and the native storage already
matched Chromium; only the placement, the brand check and the
conversion were wrong. Phase 417 left both properties on the
bridge.

## What changed

Both context prototypes expose shared receiver-checked accessor
pairs for `textAlign` and `textBaseline` (`get` length 0, `set`
length 1; enumerable and configurable; no own `prototype`; neither
is a constructor); association erases the legacy own accessors for
both interfaces. The brand check comes first for both halves: a bad
or cross-interface receiver throws `Illegal invocation` before any
conversion is attempted, so a throwing `toString` on a bad receiver
never runs. Each setter converts its value as a DOMString (string
hint) with its own prefix (`Failed to set the 'textAlign' property
on '<Iface>': `, likewise `textBaseline`), the operation realm's
traced TypeError prototype, and retention of the previous value on
any failure — the machinery Phase 1456 landed for `direction`, now
shared again. Only the exact enum strings are then assigned
(`start`/`end`/`left`/`right`/`center`; `top`/`hanging`/`middle`/
`alphabetic`/`ideographic`/`bottom`); anything else — case variants,
padding, `4`, `null`, `1n`, arrays — is ignored and retains the
previous value. There is no document-lifetime rejection, like
`direction`: a removed frame's retained contexts still take both
properties, and conversions (and their Symbol throw) still run
there. Native storage is unchanged (the `std::string` fields, saved
and restored with state, reset to `"start"`/`"alphabetic"` by
`reset()` and by canvas resize), so accepted values, `save`/
`restore`, `reset`, resize and `measureText` behaviour did not
move. The renderer's standalone bridge keeps its own accessors,
erased at association as before.

## Verification

Main was `1d004a81abe23610745168af600f9130310e399b`. Save its binary,
then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1544-both-contexts-text-align-baseline.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1544.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **157 readings, 69 mended, 0
LOST and 0 wrong** — every descriptor, brand, conversion, message,
enum, realm, storage and lifetime reading matches. A separate
navigation page checks saved and local setters both apply after
frame removal on both interfaces. The C++ suite tests the
descriptor and function shapes, brand checks on both halves of both
properties with zero conversions attempted, the enum tables against
retained sentinels, the conversion table (string hint, authored
exception identity, exact messages and realms), save/restore,
`reset` and resize clearing, `start`/`end` stored verbatim under
either direction, prototype shadowing/deletion/replacement with
saved accessors still operating, foreign-realm receivers, a removed
frame, and GC.

Predecessors in the same trial: Phase 1526's 99-reading
`save`/`restore` page, Phase 1484's 368-reading `font` page, Phase
1456's 160-reading `direction` page, Phase 1424's 164-reading
`globalAlpha` page, Phase 1401's 78-reading `reset` page, Phase
1359's 153-reading `lineDashOffset` page, Phase 1345's
270-reading `setLineDash` page and the path pages are exact or
unchanged with 0 LOST; the 1019 metrics page's answers are
identical to main (its 184 wrong readings against this Chromium
are pre-existing on main). The new text-align pixel page is exact
against Chromium (0 browser differences; 7200 pixels mended vs
main: the 60×60 block each half's `@@toPrimitive` paints during the
conversion main never ran), and the historic pixel pages
(including Phase 1526's) are pixel-identical to main apart from
the pre-existing 1359/1345/1318 browser differences (40/32/114
pixels, unchanged from main).

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1544.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignment cycles across both interfaces (valid strings,
invalid strings, numbers, null, `toString` and `@@toPrimitive`
objects, and caught Symbol throws), candidate measured main median
0.169782s, byte-identical main-copy 0.170125s (+0.20%), candidate
1.274987s (+650.95%). Median RSS was 39904 KiB for each; every
checksum was 80000.

The headline is dominated by work main did not do: it never ran the
conversion protocol and never threw for a Symbol, so the
candidate's `@@toPrimitive`/`toString` callbacks and exception
construction there are new work of the kind Chromium performs; a
plain valid assignment is one brand check, one conversion and a
string compare. The increase buys receiver validation and Blink
conversion; this is not a claim of zero overhead.

## Still open

A discarded document's untouched `textAlign`/`textBaseline` reads
still answer with retained values where Chromium answers with the
reset defaults (`start`/`alphabetic`) — the broader discard
semantics Phases 1484/1526 noted for other members; `measureText`'s
`textBaseline: "top"` ascent differs from Chromium already on main
(−3.56 against −0.203125 at 20px, a renderer baseline-offset matter
this phase does not touch); and other context members remain open.
The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
