# The event interfaces keep their members where the browser has them

**Phase 1050, finding 1050.** Six answers about the *shape* of the event
interfaces, measured against Chromium 158 on 10 December 2026 with
`tools/watch/chrome.sh` — one page, one script, printed by both browsers and
compared line for line. All of it is `src/js/DomEventBindings.cpp`; the
canvas half of the row this comes from (row 96, "The canvas interfaces keep
their members on the object") is untouched and stays open.

| asked | here, before | Chromium 158 | now |
| :--- | :--- | :--- | :--- |
| `Object.getOwnPropertyNames(Event.prototype).length` | **23** | 22 | 22 |
| `…Event.prototype`, `"isTrusted"` | a getter | `undefined` | `undefined` |
| `…MessageEvent.prototype` | **6** — `constructor data lastEventId origin ports source` | 8 — `+ initMessageEvent userActivation` | 8 |
| `…UIEvent.prototype` | **5** — `constructor detail initUIEvent view which` | 7 — `+ pseudoTarget sourceCapabilities` | 7 |
| `…MouseEvent.prototype` | **22** | 26 — `+ fromElement toElement layerX layerY` | 24 |
| `…KeyboardEvent.prototype` | **17** | 18 — `+ initKeyboardEvent` | 17 |

## What was wrong

`isTrusted` was on `Event.prototype` **and** on each event. DOM §2.2 makes
the attribute `[LegacyUnforgeable]`, which puts it on the object and nowhere
else; finding 946 added the own accessor and left the prototype's getter
standing "behind it". Two doors for one value is not a shape the browser
has: `'isTrusted' in Object.create(Event.prototype)` is `true` here and
`false` in Chromium, and a subclass that reads `super.isTrusted` is handed a
value the browser does not offer.

The other four rows are members that were **absent**. A page that stores a
`MessageEvent` and calls the legacy `initMessageEvent` on it — the path old
code takes on an event it built once — threw `TypeError: me.initMessageEvent
is not a function`. `new UIEvent('u').sourceCapabilities` was `undefined`
where the browser answers `null`, so `'sourceCapabilities' in e` was `false`,
which is the sort of test a library feature-detects with.

## What changed

**1. `Event.prototype` loses `isTrusted`** (`setup_event`). The own accessor
`new_event` defines is the only door, and it still reads the same `trusted`
flag: `new Event('t').isTrusted` is `false`, a script's `dispatchEvent`
leaves it `false`, and `Object.getOwnPropertyNames(new Event('t'))` is still
`isTrusted`.

**2. `MessageEvent.prototype.initMessageEvent`** (HTML §10.2.8). It sets
`type`, `bubbles`, `cancelable`, `data`, `origin`, `lastEventId`, `source`
and `ports`, and refuses to run while the event is dispatching, which is
`initEvent`'s rule in this file. The answers with fewer arguments are the
browser's, measured, not the spec's reading of them: no fourth argument
means `data` is **`null`** (not `undefined`), `origin` and `lastEventId` are
the empty string, `source` is `null`, and `ports` is empty. The `ports`
argument is a `sequence<MessagePort>`, and WebIDL's conversion of it was
measured seven ways on Chromium 158 before it was written down here:

| eighth argument | Chromium 158, and now this engine |
| :--- | :--- |
| `undefined` | an empty list |
| `null`, `5`, `"ab"` | `TypeError: … The provided value cannot be converted to a sequence.` |
| `{}` (no callable `Symbol.iterator`) | `TypeError: … The object must have a callable @@iterator property.` |
| `[1]` | `TypeError: … Failed to convert value to 'MessagePort'.` |
| `[]` | an empty list |

The port test is the transfer list's own (`MessagePortState`,
`include/litebird/js/JsOps.hpp`), because a port is made by a transfer list
and by nothing a page can write; the iteration is `js_iterable_to_vector`,
the language's rule, after the two sentences WebIDL says before it.

**3. `MessageEvent.prototype.userActivation`** answers `null`. On a message
the browser dispatched itself it is a `UserActivation`; this engine has no
such interface and no event it did not build.

**4. `UIEvent.prototype.pseudoTarget` and `.sourceCapabilities`** answer
`null`, which is what Chromium answers on a constructed event — a
`sourceCapabilities` is an `InputDeviceCapabilities` only an input event the
browser dispatched carries, and `pseudoTarget` is Chromium's own handle on
the element a pseudo-class was matched against.

**5. `MouseEvent.prototype.fromElement` and `.toElement`** (UI Events §3.5)
read the same `relatedTarget` from two sides. Measured on Chromium 158 with
`relatedTarget: document.body`:

| type | `fromElement` | `toElement` |
| :--- | :--- | :--- |
| `mouseover`, `click`, `mousemove` | the related target | `null` |
| `mouseout` | `null` | the related target |
| any type, no related target | `null` | `null` |

## How it was verified

    WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch bash tools/watch/chrome.sh \
        /tmp/probe/proto.html /tmp/probe/beh.js      # the browser's 13 lines
    ./build/litebird /tmp/probe/beh.html             # this engine's 13 lines

The two outputs are identical, line for line, for the seventeen questions:
the four prototype counts, `Event.prototype.isTrusted` undefined, the seven
fields `initMessageEvent` sets, the two answers it leaves alone with fewer
arguments, `initMessageEvent.length` 1, `userActivation` null, both UIEvent
members null, the four alias pairs, the own accessor before and after a
dispatch, and the seven conversions of `ports`.

    make test

runs the new suite, `tests/suites/1050-the-event-interfaces-keep-their-members.cpp`,
which holds those seventeen answers as strings; 962 suites pass. Two suites encoded the old
shape and move with it: `tests/suites/946-…cpp` asked for the prototype
getter that finding 946 left behind and now asks for its absence, which is
the browser's answer.

## What is still open

- **`layerX` and `layerY`** on `MouseEvent.prototype` (24 of the browser's
  26 names). They are not in any standard: Chromium computes them against
  the layer the target belongs to, and a constructed event with no layout
  answers its `clientX`/`clientY`. Nothing in this engine names a layer, so
  the answer would be right for a constructed event and a guess for a real
  one; that is a measurement of its own.
- **`KeyboardEvent.prototype.initKeyboardEvent`.** Chromium's legacy
  initialiser is not the spec's: measured, `initKeyboardEvent('q', true,
  true, window, 'b', 3, 'Shift Control', true)` sets type, bubbles,
  cancelable and location, leaves `key` and `repeat` alone, and turns
  `ctrlKey` on from `Control` while `Shift` in the same string does not set
  `shiftKey`. That is four answers with a rule this phase could not state
  honestly from one run, so it is left for the phase that measures it.
- **`EventTarget.prototype.when`** (the browser's 5th name; this engine has
  4), `DOMException.prototype`'s own `code`/`message`/`name` — this engine
  puts them on the instance where the browser has three prototype getters —
  and `ImageData.prototype.pixelFormat`. The last two touch
  `src/js/DomBindings.cpp`, which two open pull requests already change
  (#924, #1024); they are not done in passing here.
- **The canvas half of row 96**: `CanvasRenderingContext2D.prototype` has 2
  own names where the browser has 75, and `CanvasGradient`, `CanvasPattern`,
  `BroadcastChannel` and `SharedWorker` are not defined.

## Files

`src/js/DomEventBindings.cpp`,
`tests/suites/1050-the-event-interfaces-keep-their-members.cpp`,
`tests/suites/946-composedpath-hides-a-closed-tree-and-events-name-their-parts.cpp`
(one assertion, the stale prototype getter),
`docs/tasks/the-canvas-interfaces-keep-their-members-on-the-object.md`,
`docs/tasks/1009-the-canvas-interfaces-keep-their-members-on-the-object.md`.
