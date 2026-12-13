# `initKeyboardEvent` and `layerX`/`layerY` were missing, and their rules were guessed from the arguments

**Finding 1074.** Measured on Chromium 158 with `tools/watch/chrome.sh`, and on
this engine with `build/litebird --run-script`. The trial `kbl` (645 lines)
and the probe `mend.html` are the evidence; the phase doc has the rules.

**What was missing.** At the base of this branch, `c28f7f4` (main), the event
family in `src/js/DomEventBindings.cpp` has `initMouseEvent`,
`getModifierState` and the `KeyboardEvent` branch with its constants, and its
`src` and `include` have no `initKeyboardEvent` and no `layerX`. A page that
called `initKeyboardEvent` got a `TypeError` for a missing function. A page that
read `layerX` got `undefined`.

**Where it came from.** This clone is shallow and starts at `c28f7f4`, so the
commit that first left the two names out of the engine cannot be named from
here (`git log -S` finds nothing before the base). Phase 1050 measured both
names as missing and left them open with the reason: `layerX` and `layerY`
are not in any standard, and this engine does not name a layer; and
`initKeyboardEvent` is a legacy initialiser whose one measured run did not
state a rule. Phase 1061's task file names both as its own open items.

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
  treat as one;
- the value was not fixed at the dispatch, where the browser fixes it.

Each of these was a rule the first version had not measured. The second
version measures them (the phase doc, "What Chromium 158 does") and the two
suites check them against Chromium's lines.

**What the measurement separated.**

- The receiver of `layerX` is the family that has the layer members:
  MouseEvent, PointerEvent, WheelEvent and DragEvent. An Event, a UIEvent, a
  KeyboardEvent and a FocusEvent are a `TypeError`.
- With a view, the pointer includes the page's scroll; without one, it does
  not. Lander's measurement at scroll 100: an event at 100,80 reads 30,145 with
  the view and 30,45 without it.
- `initKeyboardEvent`'s fifth argument is a `keyIdentifier`, which this event
  does not keep, so the event's `key` stays as it was.

**Still not right, and not this finding's.** A `position: sticky` box is not a
layer in this engine (the trial's 12 sticky lines), and the view cannot be
scrolled in this engine, so the scrolled values are measured on Chromium only.
The BigInt literal in `location` is a SyntaxError here and a TypeError in
Chromium, which `main` also gets wrong. `DragEvent` is absent from the engine.
The phase doc lists these.
