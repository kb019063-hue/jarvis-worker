# Finding 1401: reset kept a captured context

## Wrong

`reset()` was an own property installed per HTML context at
`getContext("2d")` time, closing over that context, and offscreen contexts
had no `reset` at all — `OffscreenCanvasRenderingContext2D.prototype` carried
none, so an offscreen context threw `reset is not a function`. Chromium
exposes one brand-checked prototype method on both interfaces. Phase 1139
left the resulting wrong reading (`off snapshot survives reset`) open by
name, and Phase 1359 recorded offscreen `reset` as still missing.

## Change

[Phase 1401](../phases/1401-both-contexts-reset.md) puts one shared
receiver-checked `reset` prototype method on both context interfaces and
erases the legacy own property at association. The native operation was
already exact — bitmap clear, path/clip/transform clear, stack discard, full
drawing-state reset — so only placement and branding changed: a bad or
cross-interface receiver throws the operation realm's `Illegal invocation`
TypeError, valid receivers act on themselves, saved methods keep operating
on their receiver after shadowing, deletion and frame removal, and no
per-context native capture remains. Calling the method on a retained
removed-frame context still resets it, like the other migrated members.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1401.py --main MAIN_BINARY
--candidate build/litebird` reports 78 readings, 43 mended, 0 LOST and 0
wrong against Chromium 158; the reset pixel page is exact against Chromium
with 3416 pixels mended vs main, and Phase 1139's dash page now matches
Chromium exactly. The C++ suite is
`make -j2 suite SUITE=tests/suites/1401-both-contexts-reset.cpp`.

## Open

`globalAlpha`, `direction` and `font` keep the same own-accessor conversion
defects, `save`/`restore` are still not prototype members, and other canvas
members remain open, so the
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
stays open.
