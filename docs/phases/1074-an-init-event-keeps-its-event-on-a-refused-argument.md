# A refused argument leaves the event as it was, and the two open items of Phase 1061 are measured

**Phase 1074, finding 1074.** Closes the two items that Phase 1061 left open
on its own row: `KeyboardEvent.prototype.initKeyboardEvent`, and `layerX` and
`layerY` on `MouseEvent.prototype`. Both are absent from the engine, and
both are measured on the same page as the rest of the event family in
`src/js/DomEventBindings.cpp`.

## What was missing

- **`initKeyboardEvent` does not exist.** `KeyboardEvent.prototype` has its
  constants and `getModifierState`, and no `initKeyboardEvent`. A page that
  calls it gets a `TypeError` before anything happens, so there is no event
  state to leave wrong. The method is the legacy UI Events one, and Chromium
  158 takes its arguments in this order: type, bubbles, cancelable, view
  (`Window?`), `keyIdentifier` (a string the event does not keep, so `key`
  stays as it was), `location` (`unsigned long`), then the four modifiers.
- **`layerX` and `layerY` do not exist.** `MouseEvent` has `pageX`, `offsetX`
  and their kin. `layerX` and `layerY` are the coordinates of the pointer
  relative to the nearest positioned element, and this engine does not have
  them.

## What Chromium 158 does

Measured with `tools/watch/chrome.sh` on one page (`#p` absolutely positioned
at left 100, top 50, with a 7px border, and a static `#s` inside it; a
relatively positioned root-level `#r` with `#rin` inside it; `#d` for the
dispatch cases). The engine's output for the same script was identical line
for line.

- **A refused argument leaves the event unchanged.** A `view` that is not a
  window (a number), a `keyIdentifier` whose `toString` throws, and a
  `location` whose `valueOf` throws each throw a `TypeError` and leave the
  event as it was. The four booleans cannot refuse, so they are not refused.
- **A call with no arguments leaves the event unchanged** and throws a
  `TypeError`. A call with one argument succeeds and takes the defaults for the
  others.
- **A call on an event that is being dispatched is a no-op.** A valid call
  returns without changing the event, a call with no arguments throws, and a
  refused conversion throws (the conversions run first, as Phase 1061 has them
  do for the other `init…Event` methods). After the dispatch the event is
  what it was before it.
- **`layerX` and `layerY`** are the pointer less the origin of the nearest
  positioned element, the target itself included, or the document (origin 0)
  when there is none. The origin is the border box. Measured: a target at
  `clientX` 130, `clientY` 80 inside `#p` reads 30 and 30; a target in the
  relatively positioned root-level `#r` at `clientX` 30, `clientY` 20 reads 25
  and 17; a static target with no positioned ancestor reads the pointer less
  the document origin, so `(30, 20)` at `#s` (inside `#p`) reads `-70, -30`.
- **With no target**, `layerX` is `pageX`: `clientX` plus the view's scroll, or
  `clientX` alone when the event has no view. A fresh `MouseEvent` at
  `(30, 20)` reads `30, 20`. `initMouseEvent` with a null target at `(44, 55)`
  reads `44, 55` at scroll 0.
- **The scroll is left out of the target case.** Chromium reads a target inside
  `#p` at `clientY` 80 as 30 with the view scrolled to 100, which is `80 − 50`,
  not `80 + 100 − 50`. The scroll is added only for the no-target case, which
  is what the code below does.

## What changed

- `include/litebird/dom/Element.hpp`: `Element` keeps a `layout_positioned`
  flag next to its layout box, set by `set_layout_positioned` and cleared with
  the box in `clear_layout_box`. A box is positioned when its `position` is not
  `static`.
- `src/layout/LayoutTree.cpp`: the layout sync that sets an element's box also
  sets that flag from the box's style, so the flag is there whenever the box is.
- `src/js/DomEventBindings.cpp`:
  - `initKeyboardEvent` in the `KeyboardEvent` branch, with the argument order
    above. It converts every argument before it writes one, and it asks whether
    the event is dispatching after the conversions, as `initMouseEvent` does.
  - `layerX` and `layerY` in the `MouseEvent` branch, from `layer_coordinate`:
    no target gives `clientX` (plus the view's scroll when there is a view),
    a target gives the pointer less the nearest positioned element's origin
    (the layout runs first, as `getBoundingClientRect` runs it).

- `tests/suites/1050-the-event-interfaces-keep-their-members.cpp`: Phase 1050's
  suite quoted the number of names on `MouseEvent.prototype` as 24, with
  `layerX` and `layerY` open. Chromium 158 has 26 (measured for this phase:
  `counts 22|8|7|26|18` for `Event`, `MessageEvent`, `UIEvent`, `MouseEvent`
  and `KeyboardEvent`, identical in the engine after this change). The expected
  value is 26 and its comment says the two names came with this phase. Nothing
  else in 1050 changes.

## How it was verified

- `make -j2 all` builds `build/litebird`; the probes in the suite's header were
  run on Chromium 158 and on the engine, and the 17 lines of the keyboard,
  dispatching and layer probe are identical.
- `tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`
  holds those 17 lines. `make suite SUITE=…` passes it, and
  `make -j2 asan-suite SUITE=…` passes it with no sanitizer report.
- The lanes of "What done means", on the tree this phase ends with:
  - `make test`: 980 suites passed. Its first run failed on suite 1050's count
    (see above), and passed after that count was made 26.
  - `make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`,
    `xml-conformance`, `wpt` and `diff-trees`: exit 0.
  - `make diff-xml`: exit 0, with lxml installed. Its first run stopped because
    lxml was not in the sandbox.
  - `make fuzz`: exit 0, 0 findings in every fuzzer, run on
    `build-asan/litebird` (`make asan-build`, which builds the engine with the
    sanitizers and no unit suites).
  - `tools/ci/check_suites.py` and `tools/ci/check_docs.py --base origin/main`:
    exit 0.

## What is still open

- **The scroll case of `layerX` and `layerY`.** `window.scrollTo` is a no-op
  in this engine, so a test cannot scroll the view. The formula is measured on
  Chromium (above) and the code follows it, but the suite does not assert the
  scrolled values.
- **`offsetX` and `offsetY` on a target inside a positioned element.** Chromium
  reads 10 and 0 there, the coordinate relative to the target's padding edge,
  and this engine reads the page coordinate (130 and 80), because `offsetX` is
  still the `clientX` alias it was written as in `5c319ff48`. That is a
  different gap, not row 101's, and it is not touched here.
- **The `require_args` sentence for a missing argument** (`'MessageEvent.initMessageEvent': 1
  argument required…`) is still this engine's wording, as Phase 1061 left it.
  The 1061 task file calls it a separate task because every suite that quotes
  it would change. Row 884 therefore stays open for that sentence and is not
  struck.

## Files

`src/js/DomEventBindings.cpp`, `include/litebird/dom/Element.hpp`,
`src/layout/LayoutTree.cpp`,
`tests/suites/1050-the-event-interfaces-keep-their-members.cpp` (one count),
`tests/suites/1074-an-init-event-keeps-its-event-on-a-refused-argument.cpp`,
`docs/phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`,
`docs/findings/1074-an-init-event-keeps-its-event-on-a-refused-argument.md`.
