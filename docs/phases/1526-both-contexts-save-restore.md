# Phase 1526: save and restore on both context prototypes

## What was wrong

HTML contexts already carried `save`/`restore` as prototype methods
(from an earlier bounded repair), but every offscreen context carried
its own closures, installed per context by
`install_offscreen_canvas_save_restore` on top of the renderer's
bridge members. So on `OffscreenCanvasRenderingContext2D` the pair
were own properties: `hasOwnProperty('save')` was true, replacing or
deleting `OffscreenCanvasRenderingContext2D.prototype.save` changed
nothing (there was no such member), a saved function could not be
taken from the prototype, and a bad receiver got the bespoke message
`OffscreenCanvasRenderingContext2D.save: invalid receiver` instead of
`Illegal invocation`. HTML's pair were prototype methods and already
brand-checked, but they kept operating on the retained native stack
after the owner document was discarded, where Chromium resets the
drawing state and both are inert. Phases 1359, 1401, 1424, 1456 and
1484 left "`save`/`restore` prototype placement" open in so many
words.

## What changed

Offscreen `save`/`restore` are now registered as prototype methods
in `setup_canvas_2d_context`, with the same brand check as HTML's
(actual receiver, interface slot, `Illegal invocation` on failure),
and association erases the bridge's legacy own pair for both
interfaces. The paint-mirror machinery moves verbatim behind them,
keyed off the receiver's exotic: a frame is captured only from a
valid ordinary mirror (never an author shadow), restore writes
mirrors back directly and never calls `[[Set]]`, an empty restore
stays a true no-op, and the stack-cap early return is unchanged.
Creating the exotic is split out as
`initialize_offscreen_paint_mirrors`, called where the closures used
to be installed. One capture gap closes with the move: when the
author has deleted the own mirror slot, `save` now captures the
native value (colour, width or operation), as Chromium's prototype
accessors read native state; restore writes it back only if a slot
exists again by then. HTML's pair gain the discarded-document check
the `font` accessor already reads (`CanvasCoordinateLifetime`): after
the brand check, a context whose document was discarded returns
`undefined` and touches neither stack — matching Chromium, where
sets still land but the stack is inert. Offscreen contexts have no
document and are unaffected. Native stack behaviour, mirror
semantics, `reset()` and resize clearing, and rendering are
otherwise unchanged.

## Verification

Main was `87cac3596ccf352c1fdd024a0405cc207ec96918`. Save its binary,
then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1526-both-contexts-save-restore.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1526.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **99 readings, 21 mended, 0 LOST
and 0 wrong** — every descriptor, brand, stack, shadow, mirror,
realm, lifetime and GC reading matches. A separate navigation page
checks saved and local prototype `save`/`restore` both stay inert
after frame removal on HTML and both apply on offscreen. The C++
suite tests the descriptor shapes, brand checks with the exact
message on both halves, zero conversion of arguments (including
Symbols), the full state round trip, nesting and underflow, paint
identity and translucent exactness, `reset()`/resize clearing,
prototype replacement/deletion with shadows surviving, the offscreen
mirror rules (author shadow, deleted slot, setter never called on
restore, converted width), cross-realm saved methods with errors in
the function's realm, a removed frame, and GC.

Predecessors in the same trial: Phase 1484's 368-reading `font` page,
Phase 1456's 160-reading `direction` page, Phase 1424's 164-reading
`globalAlpha` page, Phase 1401's 78-reading `reset` page, Phase
1359's 153-reading `lineDashOffset` page, Phase 1345's
270-reading `setLineDash` page and the path pages are exact or
unchanged with 0 LOST; the 1019 metrics page's answers are identical
to main (its 184 wrong readings against this Chromium are
pre-existing on main). The new save/restore pixel page is exact
against Chromium (0 browser differences; 0 pixels changed vs main,
whose closures already painted these stacks correctly — placement,
not pixels, is what moved), and the historic pixel pages are
pixel-identical to main apart from the pre-existing
1359/1345/1318 browser differences (40/32/114 pixels, unchanged from
main).

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1526.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 save/restore cycles across both interfaces (each saving,
repainting and restoring), candidate measured main median
0.373095s, byte-identical main-copy 0.374106s (+0.27%), candidate
0.388394s (+4.10%). Median RSS was 39296 KiB for each; every checksum
was 80000.

The increase is the brand slot check and prototype dispatch
replacing a captured closure call; the mirror capture work itself is
unchanged, moved verbatim.

## Still open

A discarded document's untouched drawing-state reads still answer
with retained values where Chromium answers with the reset defaults
(the inert stack is matched here; the state reset itself is the
broader discard semantics other members share); offscreen
`fillStyle`/`strokeStyle`/`lineWidth`/`globalCompositeOperation`
remain own mirrors rather than prototype accessors; and other
context members remain open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
