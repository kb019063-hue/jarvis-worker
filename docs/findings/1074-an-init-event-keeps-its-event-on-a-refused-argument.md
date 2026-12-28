# `initKeyboardEvent` and `layerX`/`layerY` were missing, and their rules were guessed from the arguments

**Finding 1074.** Measured on Chromium 158 with `tools/watch/chrome.sh`, and on
this engine with `build/litebird --run-script`. The trial `kbl` (645 lines),
Lander's page `lz` (191 lines) and the probes of the two suites are the
evidence; the phase doc has the rules.

**What was missing.** On `origin/main` the event family in
`src/js/DomEventBindings.cpp` has `initMouseEvent`, `getModifierState` and the
`KeyboardEvent` branch with its constants (since `5c319ff4`, the DOM bindings
commit). Its `src` and `include` have no `initKeyboardEvent` and no `layerX`,
at any commit. A page that called `initKeyboardEvent` got a `TypeError` for a
missing function. A page that read `layerX` got `undefined`.

**Where it came from.** `git log -S` over `origin/main`, restricted to `src`
and `include`, finds no commit that adds either name, and none that removes
one. `5c319ff4` has neither. The first commit that names either one anywhere is
`81027474` (Phase 1050), whose suite records both as missing, and whose count of
`MouseEvent.prototype` names is the one this phase corrects. Phase 1050 left
them open with the reason: `layerX` and `layerY` are not in any standard, and
this engine does not name a layer; and `initKeyboardEvent` is a legacy
initialiser whose one measured run did not state a rule. Phase 1061's task file
names both as its own open items.

**What Lander's trial showed on the first version (head `82e5fa8`).** The
first version of this phase was measured against Chromium 158 by Lander, who
found:

- eight lines lost on a new page, all of one kind: the two members took any
  receiver, so a `KeyboardEvent` method could initialise a `MouseEvent`, and
  the `layerX` getter answered `0` on an `Event`, where the browser throws;
- `repeat` survived the call, where the browser sets it to `false`;
- `location` was not an unsigned long, so `-1` did not read `4294967295`;
- fractions of a layer coordinate were rounded where the browser cuts them;
- a transformed box is a layer in the browser, which the first version did not
  treat as one.

Each of these was a rule the first version had not measured. The second
version measures them (the phase doc, "What Chromium 158 does") and the two
suites check them against Chromium's lines.

**What Lander's trial showed on the second version (head `b4b2c0e`).** The
second version fixed the two values in the dispatch: every MouseEvent dispatch
worked out both values, whether or not anything read them. Lander found:

- the cost: 150 dispatches of a MouseEvent, with a width written before each and
  no listener, took 2122 to 2188 ms, against 3 ms on `main` and 0 ms in Chromium.
  It was a whole layout per dispatch, and the browser pays one only where a
  listener reads `layerX`. Junco had measured the same cost on an earlier
  trial, at 2197, 2167 and 2243 ms against 3, 2 and 2 ms on `main`;
- the value was wrong in the browser's cases: the browser works the value out at
  the first read of `layerX` or `layerY`, from the layout of that moment, and
  keeps it. A layer moved in a listener before the first read gives 120 and 55
  in the browser and 150 and 70 with the second version; a second dispatch to
  the same target gives 150 in the browser and 120 with the second version;
  `initMouseEvent` after the dispatch drops the value in the browser (250 and 120
  at the next read) and not in the second version (150 and 70).

The mend moves the value to the first read, keeps it through a later dispatch to
the same target, and drops it on the init of the event. It also makes an offset
read a first read (the browser's two `layerX` lines after an `offsetX` read agree
with this). The dispatch does no layout now: 150 dispatches with no listener take
3 ms, and the other rules of the second version are unchanged.

**What the measurement separated.**

- The receiver of `layerX` is the family that has the layer members:
  MouseEvent, PointerEvent, WheelEvent and DragEvent. An Event, a UIEvent, a
  KeyboardEvent and a FocusEvent are a `TypeError`.
- With a view, the pointer includes the page's scroll; without one, it does
  not. Lander's measurement at scroll 100: an event at 100,80 reads 30,145 with
  the view and 30,45 without it.
- `initKeyboardEvent`'s fifth argument is a `keyIdentifier`, which this event
  does not keep, so the event's `key` stays as it was.
- `defaultPrevented`: a call outside a dispatch clears it; a call during a
  dispatch changes nothing, so a listener that prevents and then initialises
  still reads `true`.

**Still not right, and not this finding's.** A `position: sticky` box is not a
layer in this engine (the trial's 12 sticky lines), and the view cannot be
scrolled in this engine, so the scrolled values are measured on Chromium only.
The BigInt literal in `location` is a SyntaxError here and a TypeError in
Chromium, which `main` also gets wrong. `DragEvent` is absent from the engine.
`offsetX` and `offsetY` answer `clientX` and `clientY` here, and the browser
gives other values (6 lines of `lz`, `offsetX` read after the layer moved).
The phase doc lists these.
