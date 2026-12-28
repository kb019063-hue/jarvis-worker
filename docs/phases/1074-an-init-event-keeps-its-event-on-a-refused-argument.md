# A refused argument leaves the event as it was, and `layerX` and `layerY` follow the layer

**Phase 1074, finding 1074.** Closes two of the open items that Phase 1061's
task file names for its own work: `KeyboardEvent.prototype.initKeyboardEvent`,
and `layerX` and `layerY` on `MouseEvent.prototype`. Neither was in the engine.
Lander's trial of the first version of this phase (head `82e5fa8`, comments of
12 December 2026 on #1074) found eight lines lost against `main` and several
rules not yet right. The second version (head `b4b2c0ef`) fixed the value at
each dispatch, which made every mouse event with a layout pending pay a layout
(about 2.1 s per 150 dispatches on a page with no listener). This version
works the value out at the first read, as the browser does. The `require_args`
sentence is out of scope, as the task file says.

## What was missing

- **`initKeyboardEvent` did not exist.** `KeyboardEvent.prototype` had its
  constants and `getModifierState`, and no `initKeyboardEvent`. A page that
  called it got a `TypeError` for a missing function.
- **`layerX` and `layerY` did not exist.** `MouseEvent` had `pageX`, `offsetX`
  and their kin, and no layer coordinates.

The names have never been in the engine's source on `origin/main`. `git log -S`
over `origin/main`, restricted to `src` and `include`, finds no commit that adds
`initKeyboardEvent` or `layerX`. The DOM bindings commit `5c319ff4`, which
brought in `initMouseEvent` and `getModifierState`, has neither name, and no
commit removed them. The first commit that names either one anywhere is
`81027474` (Phase 1050), whose suite records both as missing. Phase 1050 left
them open; see `docs/phases/1050-the-event-interfaces-keep-their-members.md`,
"What is still open".

## What Chromium 158 does

The rules below are measured on Chromium 158 with `tools/watch/chrome.sh`, in
the trial `kbl` (645 lines; the generator is `.scratch-1074/gen_kbl.py`, and the
trial is Lander's, with the same count), in Lander's page `lz` (191 lines, the
rules of the layer) and in the probes of the two suites.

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
- After a call the event's `repeat` is `false`. The flags of `preventDefault`
  and `stopPropagation` are cleared when the call is made outside a dispatch:
  an event that was prevented reads `defaultPrevented` `false` after the call
  (measured in the suite's probe; Chromium and the engine agree). A call made
  during a dispatch changes nothing, so a listener that prevents the event and
  then initialises it still reads `defaultPrevented` `true`.

**`layerX` and `layerY`:**

- They are accessors named `get layerX` and `get layerY`. Their receiver is
  checked: a MouseEvent, a PointerEvent, a WheelEvent or a DragEvent is
  accepted, and an Event, a UIEvent, a KeyboardEvent or a FocusEvent is a
  `TypeError`. They are not own properties of an event; `layerX in e` is true
  on the MouseEvent family.
- The layer is the nearest element-or-self that is positioned or transformed.
  A transformed box is a layer in Chromium, and its layer origin moves by the
  `translate` of its transform. In the probe of the first suite the box is 50
  by 20 with `translate(15px, 25px)` and sits 60px below the top of the page
  (after a 60px block); an event at 0,0 reads `0 - (0 + 15)` = -15 across and
  `0 - (60 + 25)` = -85 down, which is the -15,-85 the suite checks. Lander's
  comment gives -15,-129 for the same translate in his page; that is the same
  formula with the box further down (its layer origin is 129 - 25 = 104 down).
- The value is the pointer less the layer's origin. With a view, the pointer is
  the page position, which includes the scroll. Lander's measurement: with the
  page scrolled to 100, an event at 100,80 on a `position: relative` box reads
  30,145 with `view: window` and 30,45 without a view.
- A fraction is cut towards minus infinity: 250.7 with an origin at 100 reads
  150.
- **The value is worked out at the first read.** The first read of `layerX` or
  `layerY` after the event has its target works out both values, from the
  layout of that moment, and keeps them. The read does not wait for the
  dispatch: a layer moved in a listener before the first read is seen (in
  Lander's `lz`: 120 and 55, and 150 and 70 for the second version); a layer
  moved after the first read is not (the value stays what the first read gave).
- **From that read on, the pair stays**, through a later dispatch to the same
  target (Lander's `lz`: dispatched twice with a move between, 150 both times).
  An `initMouseEvent` or any other init of the event drops it: after the
  dispatch, `initMouseEvent` leaves the next read at the new layer (250 and
  120 in `lz`, where the second version said 150 and 70).
- **An offset read is a first read too.** Reading `offsetX` or `offsetY` works
  the pair out and keeps it, as a `layerX` read does. This is measured only by
  the two `layerX` lines of `lz` that follow an `offsetX` read: the browser
  gives 150, the engine gives 150 now and 120 before this mend. The value of
  `offsetX` itself differs (see "What is still open").

## What changed

Three source files, two suites (one renamed) and the docs:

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
    `layer_value` computes one value from the pointer and the layer.
    `layer_read` works out both values at the first read (and at the first
    `offsetX` or `offsetY` read), and keeps them with the target they were kept
    for, as a `weak_ptr`, so a target taken away is not matched by a new node at
    its address. Each init method clears the kept pair. A dispatch to another
    target drops it. The dispatch itself does no layout.
- `tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`:
  the refusals, the no-argument call, the one-argument call, and the call on a
  dispatching event.
- `tests/suites/1074-a-layer-is-fixed-at-the-first-read-and-a-transform-is-a-layer.cpp`
  (renamed from `...-at-the-dispatch-...`): the receivers, `repeat` and the
  flags (inside and outside a dispatch), `location`, the floor, the value kept
  from the first read (a layer moved before it, a layer moved after it, a second
  dispatch to the same target, an `offsetX` read first), `initMouseEvent`
  dropping it, and the transformed box.

The commits of this phase on the branch are `85ca82a0` (claim), `2ff763b6`
(the implementation and the first suite), `490d41ad` (suite 1050's expected
count of `MouseEvent.prototype` names, 24 to 26, because `layerX` and `layerY`
are two of Chromium 158's 26 names), `82e5fa80` (the lanes), `c8875d42` (the
first mend), `f5a8e14f` (the merge of `origin/main`), `b4b2c0ef` (the task file of
Phase 1061) and the commit of the first-read mend, which is the last.

## How it was verified

- `make -j2 all` builds `build/litebird` after the mend.
- The suites, each alone with `make suite SUITE=…`: the two of this phase, and
  1050, 1061, 1073 and 1076. All pass.
- The trial `kbl`, through `build/litebird --run-script .scratch-1074/kbl.js
  .scratch-1074/kbl.html`, gives 645 lines, the same output as before the mend.
  Against Chromium 158 it differs on 95 lines:
  - 77 scrolled lines. This engine cannot scroll the view (`window.scrollTo`,
    `scrollBy` and `scrollTop` leave `scrollY` at 0), so the scrolled cases
    cannot be run here.
  - 6 lines on a `position: sticky` box and 6 on a box nested inside one. The
    engine parses `sticky`, but does not make a sticky box a layer; the nested
    lines also differ by 2px in y, which the sticky ancestor's offset causes.
  - 4 BigInt lines. `10n` is a SyntaxError here; Chromium 158 answers a
    TypeError. `main` has the same SyntaxError.
  - 2 lines on `DragEvent`, which this engine does not have.
- Lander's page `lz` (191 lines in Chromium), run the same way: the engine gives
  183 of the 191 lines the browser gives. The 8 that differ are 6 values of
  `offsetX` (the engine answers 200 where the browser says 150; see below) and
  the 2 lines of `DragEvent` (the constructor is missing here). Every line of the
  first-read rule, the second-dispatch rule and the `initMouseEvent` rule agrees.
- The timing probe `t` (Lander's, on 800 small boxes, 150 iterations, one core;
  milliseconds, after the mend):
  - a width written and a MouseEvent dispatched, no listener: 3 ms (2 to 3 ms in
    the runs). The second version measured 2122 to 2188 ms here, and Chromium 0.
  - a listener that reads `layerX`: 2220 to 2274 ms. The engine's layout is what
    costs it: the width-read row, which lays out just the same, takes 2165 to
    2250 ms. Chromium takes 39 ms for this row. This is open (see below).
  - 20,000 MouseEvents dispatched with nothing written: 244 ms (main 211 to 256).
- The probe of the first suite gives the same lines on Chromium and on the
  engine, for the receivers, `repeat`, the flags, `location`, the floor, the
  first-read values and the transformed box.
- The checks of "What done means", on the mended tree (this branch with
  `origin/main` as merged): `make -j2 test`, `conformance`, `js-conformance`,
  `dom-conformance`, `url-conformance`, `xml-conformance`, `wpt`, `diff-trees`,
  `diff-xml` (with lxml 6.2.1), `tools/ci/check_suites.py` and
  `tools/ci/check_docs.py --base origin/main`. All exit 0. The floors are not
  lowered.
- `make -j2 fuzz`, with the sanitizer build (`make -j2 asan-build`): no finding in
  any part. The network part also ran on `build-asan/litebird` ("57 curated +
  150 mutations, 0 finding(s)"), since `make fuzz` runs it on the plain build.
- `make -j2 asan-suite SUITE=…` on both suites of this phase, after the push of the
  mend (`90b47788`): both pass, under the sanitizers.

## What is still open

- **`position: sticky`.** A sticky box is not a layer in this engine, which
  accounts for the 12 sticky lines of the trial.
- **The scroll of the view.** The formula includes the scroll, but this engine
  cannot scroll, so no suite checks the scrolled values.
- **Rotate and scale.** Only the `translate` of a transform moves the layer
  origin here; a rotate or a scale is not measured.
- **`offsetX` and `offsetY`.** The engine answers them with `clientX` and
  `clientY`, which is not what the browser does (6 lines of `lz`). This phase
  makes an offset read a first read, and does not change the offset values.
- **A dispatch to another target.** The kept pair is dropped. Chromium's
  behaviour for this case is not measured here.
- **The cost of a layer read.** A `layerX` read after a width write lays out, as
  the engine's width read does, so each such read costs one layout (2.2 s for
  150 reads in the probe; Chromium 39 ms). The dispatch itself no longer lays out.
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
`490d41ad`),
`tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`,
`tests/suites/1074-a-layer-is-fixed-at-the-first-read-and-a-transform-is-a-layer.cpp`,
`docs/phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`,
`docs/findings/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`.
