# An offset within a closed tree is measured from the viewport

Task: an event's coordinates, read across a shadow boundary, are the ones the
event was made with and nothing else. The `relatedTarget` half is measured and
fixed in [Phase 1766](../phases/1766-a-related-target-crosses-a-shadow-boundary-raw.md);
the `offsetX`/`offsetY` half is open, and is what this row is.

## What was measured

Chromium 158, `tools/watch/chrome.sh` against `build/litebird`, three doors:

- **The padding box.** A `<div>` at `left: 100px; top: 50px` with a `5px` border
  and `10px` of padding, a `mousemove` dispatched on it with `clientX: 130`
  (`clientY: 80`): Chromium reads `offsetX: 25 offsetY: 25` — the position in the
  padding box — and its own `getBoundingClientRect()` reports `{x: 100, y: 50,
  width: 130, height: 130}`. The engine reads `offsetX: 130 offsetY: 80`, which
  is `clientX`/`clientY` to the digit: `offsetX` never leaves the viewport's
  origin, on any target, dispatched or not.
- **The target's own tree.** A closed shadow tree whose `#inner` is at
  `left: 110px; top: 70px`, 50×30, inside a host at `left: 100px; top: 50px`, a
  `mousemove` on `#inner` with `clientX: 130, clientY: 80`: Chromium answers
  `20, 10` to a listener inside the tree and `30, 30` to the window and the host
  — the box of the *target the listener sees*, which is `#host` outside the
  tree. The engine answers `130, 80` to all three.
- **The pair.** `pageX`/`pageY` and `layerX`/`layerY` were not measured; the
  layer rule is [Phase 1074](../phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md)'s
  (`layerX` is worked out at the first read) and no test in the vendored corpus
  asks either across a boundary.

**Still open:** `offsetX` and `offsetY` on any target (both halves above);
`event.composedPath()` of the two `shadow-relatedTarget.html` subtests was
readable before the fix and stays as it was; and `relatedTarget` is retargeted
per struct now, so a *native* listener (`run_native_listeners`) still sees the
node the event was made with — nothing in the tree asks for the other answer.

## Files

`src/js/DomEventBindings.cpp` (`invoke_listeners`, where the coordinates would be
worked out per struct), the `EventState` fields `layer_fixed`/`layer_x`/`layer_y`,
and `tests/suites/1766-a-related-target-crosses-a-shadow-boundary-raw.cpp`.

## Described in

`docs/phases/1766-a-related-target-crosses-a-shadow-boundary-raw.md`,
`docs/findings/1766-the-related-target-was-never-retargeted.md`,
`tests/wpt/README.md` (the retired `shadow-retarget-related-target` row),
CSSOM View §5.2 ("offsetX"), DOM §2.7 ("retargeting").

## Note

The two WPT subtests that found this read `relatedTarget` out of a closed tree's
`composedPath()`; `tests/wpt/README.md` described the row as covering `offsetX`
as well, and the vendored copy of `dom/events/shadow-relatedTarget.html` reads no
`offsetX` at all — which is why the word came off the listing with the
`relatedTarget` fix and the coordinate half needs a page of its own. Build the
page from the three doors above: the dispatch is what is wrong, so a
`new MouseEvent('mousemove', {clientX, clientY})` measures it with no input
channel.
