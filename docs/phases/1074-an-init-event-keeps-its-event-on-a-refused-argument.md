# A refused argument leaves the event as it was, and `layerX` and `layerY` follow the layer

**Phase 1074, finding 1074.** Closes two of the open items that Phase 1061's
task file names for its own work: `KeyboardEvent.prototype.initKeyboardEvent`,
and `layerX` and `layerY` on `MouseEvent.prototype`. Neither was in the engine.
Lander's trial of the first version of this phase (head `82e5fa8`, comments of
12 December 2026 on #1074) found eight lines lost against `main` and several
rules not yet right. This version answers each of them. The `require_args`
sentence is out of scope, as the task file says.

## What was missing

- **`initKeyboardEvent` did not exist.** `KeyboardEvent.prototype` had its
  constants and `getModifierState`, and no `initKeyboardEvent`. A page that
  called it got a `TypeError` for a missing function.
- **`layerX` and `layerY` did not exist.** `MouseEvent` had `pageX`, `offsetX`
  and their kin, and no layer coordinates.

The gaps are in the base this branch was cut from, `c28f7f4` (main, 11 December
2026). That commit's `src/js/DomEventBindings.cpp` has `initMouseEvent`,
`getModifierState` and the `KeyboardEvent` branch, and its `src` and `include`
have no `initKeyboardEvent` and no `layerX`. This clone is shallow and starts at
`c28f7f4`, so the commit that first left the two names out cannot be named from
here. Phase 1050 measured both names as missing and left them open; see
`docs/phases/1050-the-event-interfaces-keep-their-members.md`, "What is still
open".

## What Chromium 158 does

The rules below are measured on Chromium 158 with `tools/watch/chrome.sh`, in
the trial `kbl` (645 lines; the generator is `.scratch-1074/gen_kbl.py`, and the
trial is Lander's, with the same count).

**`initKeyboardEvent`:**

- Its receiver is checked before anything else. On a MouseEvent, an Event, a
  UIEvent (new or from `createEvent`), a plain object, `null`, `undefined` and
  `KeyboardEvent.prototype` it is a `TypeError`, and nothing changes. On a
  KeyboardEvent (new, from `createEvent`, or one that was dispatched and
  prevented) it works.
- A call with no arguments is a `TypeError`. A call with one argument sets the
  type, and every other field takes its default: `bubbles` and `cancelable`
  are `false`, `view` is `null`, `location` is `0`, the modifiers are `false`,
  and `key` stays as it was.
- The arguments are converted in order: type, `bubbles`, `cancelable`, `view`
  (a `Window` or `null`; anything else is a `TypeError`), `keyIdentifier` (a
  string, which the event does not keep, so its `key` stays as it was),
  `location` (an `unsigned long`: `-1` reads `4294967295`, `1.9` reads `1`,
  `4294967297` reads `1`, `NaN` reads `0`), then `ctrlKey`, `altKey`,
  `shiftKey` and `metaKey`.
- A refused conversion (a `view` that is not a window, a `keyIdentifier` or a
  `location` whose conversion throws) leaves the event as it was. The
  conversions all run before the event is touched (finding 1061).
- After a call the event's `repeat` is `false`, and the flags of
  `preventDefault` and `stopPropagation` are cleared: an event that was
  prevented reads `defaultPrevented` `false` after the call.
- A call during a dispatch changes nothing.

**`layerX` and `layerY`:**

- They are accessors named `get layerX` and `get layerY`. Their receiver is
  checked: a MouseEvent, a PointerEvent, a WheelEvent or a DragEvent is
  accepted, and an Event, a UIEvent, a KeyboardEvent or a FocusEvent is a
  `TypeError`. They are not own properties of an event; `layerX in e` is true
  on the MouseEvent family.
- The layer is the nearest element-or-self that is positioned or transformed.
  A transformed box is a layer in Chromium, and its layer origin moves by the
  `translate` of its transform (on a 50 by 20 box with `translate(15px, 25px)`,
  an event at 0,0 reads -15,-85 in the probe of the second suite).
- The value is the pointer less the layer's origin. With a view, the pointer is
  the page position, which includes the scroll. Lander's measurement: with the
  page scrolled to 100, an event at 100,80 on a `position: relative` box reads
  30,145 with `view: window` and 30,45 without a view.
- A fraction is cut towards minus infinity: 250.7 with an origin at 100 reads
  150.
- The value is fixed when the event is dispatched. Moving the target afterwards
  changes nothing the listeners and the event read later.

## What changed

Three source files, two suites and the docs:

- `include/litebird/dom/Element.hpp`: an element keeps its layer flag and the
  `translate` of its transform, set when its layout box is set and cleared with
  it.
- `src/layout/LayoutTree.cpp`: the layout sync sets the layer flag from the
  box's style: positioned or transformed, with the translation of the transform.
- `src/js/DomEventBindings.cpp`:
  - `EventState` records the interface the event was made as, so a receiver
    can be checked against it; `this_event_as` is the brand check, which runs
    before the arguments.
  - `initKeyboardEvent` checks its receiver, converts every argument before it
    writes one, sets `location` with ToUint32, clears `repeat` and the flags,
    and sets the four modifiers from their booleans.
  - `layerX` and `layerY` are the accessors `get layerX` and `get layerY`.
    `layer_value` computes the value from the pointer and the layer, and the
    dispatch fixes the two values in `EventState`.
- `tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`:
  the refusals, the no-argument call, the one-argument call, and the call on a
  dispatching event.
- `tests/suites/1074-a-layer-is-fixed-at-the-dispatch-and-a-transform-is-a-layer.cpp`:
  the receivers, `repeat` and the flags, `location`, the floor, the value fixed
  at the dispatch, and the transformed box.

The commits of this phase on the branch are `85ca82a` (claim), `2ff763b`
(the implementation and the first suite), `490d41a` (suite 1050's expected
count of `MouseEvent.prototype` names, 24 to 26, because `layerX` and `layerY`
are two of Chromium 158's 26 names), and the later commits of the mend.

## How it was verified

- `make -j2 all` builds `build/litebird` (the build is current).
- The trial `kbl`, run through `build/litebird --run-script .scratch-1074/kbl.js
  .scratch-1074/kbl.html`, gives 645 lines, the same as the saved run. Against
  Chromium 158 it differs on 95 lines:
  - 77 scrolled lines. This engine cannot scroll the view (`window.scrollTo`,
    `scrollBy` and `scrollTop` leave `scrollY` at 0), so the scrolled cases
    cannot be run here.
  - 6 lines on a `position: sticky` box and 6 on a box nested inside one. The
    engine parses `sticky`, but does not make a sticky box a layer; the nested
    lines also differ by 2px in y, which the sticky ancestor's offset causes.
  - 4 BigInt lines. `10n` is a SyntaxError here; Chromium 158 answers a
    TypeError. `main` has the same SyntaxError.
  - 2 lines on `DragEvent`, which this engine does not have.
- The probe `.scratch-1074/mend.html` gives the same lines on Chromium and on
  the engine, for the receivers, `repeat`, the flags, `location`, the floor,
  the fixed value and the transformed box.
- Before this mend, Lander's trial found 236 differing lines against Chromium
  and 8 lines lost on the first version of the phase. This version has no
  lost line of the kinds Lander named. I have not re-run `main` on the trial
  in this session, so the claim that no line `main` gets right is lost is
  not re-checked here.
- The checks of "What done means", run on the merged tree (this branch with
  `origin/main` as of `5da8354`), all pass:
  - `make -j2 test`, `conformance`, `url-conformance` (1188/1188),
    `xml-conformance` (1718/1718), `wpt` (9570/9824 subtests, the Makefile
    floor), `diff-trees` (1500 pages per mode, 0 differ).
  - `js-conformance`: 1154/1158, at the CI floor of 1154. `dom-conformance`:
    678/678, at its floor of 678. Neither floor is lowered.
  - `diff-xml` (with lxml 6.2.1), and `fuzz` on the sanitizer build
    (`make asan-build`): no finding.
  - `tools/ci/check_suites.py` and `tools/ci/check_docs.py --base origin/main`.
  - The two suites of this phase, `make suite` on each.
  - `make asan-suite SUITE=…` on the first suite is run after the push, as
    AGENTS.md says for the sandbox.

## What is still open

- **`position: sticky`.** A sticky box is not a layer in this engine, which
  accounts for the 12 sticky lines of the trial.
- **The scroll of the view.** The formula includes the scroll, but this engine
  cannot scroll, so no suite checks the scrolled values.
- **Rotate and scale.** Only the `translate` of a transform moves the layer
  origin here; a rotate or a scale is not measured.
- **`DragEvent`, and the BigInt literal** in `location` (the trial's 6 lines).
- **The `require_args` sentence** for a missing argument is still this engine's
  wording. That is the separate task named in `docs/tasks/1061-…`.
- **The `initKeyboardEvent` modifier string.** Phase 1050 measured that
  Chromium's legacy initialiser reads a modifier string (`'Shift Control'`)
  and leaves `shiftKey` alone. The trial's lines with a modifier argument agree
  with Chromium; the string form is not otherwise measured here.

## Files

`include/litebird/dom/Element.hpp`, `src/layout/LayoutTree.cpp`,
`src/js/DomEventBindings.cpp`,
`tests/suites/1050-the-event-interfaces-keep-their-members.cpp` (the count, in
`490d41a`),
`tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`,
`tests/suites/1074-a-layer-is-fixed-at-the-dispatch-and-a-transform-is-a-layer.cpp`,
`docs/phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`,
`docs/findings/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`.
