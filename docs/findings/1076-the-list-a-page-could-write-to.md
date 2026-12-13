# The list a page could write to

**Finding 1076.** Measured on Chromium 158, 11 December 2026, with
`tools/watch/chrome.sh`; one page, 34 answers, printed identically by the browser
and — after this phase — by `build/litebird`. Named by the landing session's
`init` page, which slipped #1061 with 49 lines of one word: every one was that
the browser's `ports` array is **frozen**.

**The one that changes what a program does: `MessageEvent.ports` is an array a
page may write, here.** HTML §10.2.8 says `[SameObject] readonly attribute
FrozenArray<MessagePort> ports`; a `readonly` attribute can be got round by a
page with `defineProperty`, so the type that matters is `FrozenArray`:

```
var e = new MessageEvent('m');
e.ports.push(port)                 // Chromium: TypeError: … not extensible
                                   // this engine: 1 — the array grew
e.ports[0] = 7                     // Chromium: TypeError (strict); here: taken
e.ports.length = 5                 // Chromium: TypeError (strict); here: taken
Object.defineProperty(e.ports, …)  // Chromium: TypeError; here: taken
Object.isFrozen(e.ports)           // Chromium: true; here: false
```

A page handing a `MessageEvent` to a library could not tell whether the list it
was reading was the list the browser gave it, because anyone could append to it.
Measured on all four ways this engine makes one — `new MessageEvent('m')`, the
constructor given a list, `document.createEvent('MessageEvent')` and
`initMessageEvent` — and on 11 readings each.

**Three around it, measured in the same run:**

- **The constructor's `source` was not converted.** A field of kind *object*
  takes anything, so `new MessageEvent('m', {source: document.createElement('div')})`
  made an event. Chromium refuses it, and refuses in two sentences that separate
  the two failures: not an event target at all (a plain object, a number, a
  string, a symbol) is *Failed to read the 'source' property from
  'MessageEventInit': Failed to convert value to 'EventTarget'.*; an event target
  that is neither the window nor a port (a `document`, a `div`) is *The optional
  'source' property is neither a Window nor MessagePort.* A `document` in the
  **`initMessageEvent`** `source` is accepted (finding 1061 measured it) and
  refused here — the browser's own inconsistency, and this engine keeps each
  where the browser has it.
- **The constructor's `ports` was not converted either**: `{ports: 5}` made an
  event whose `ports` was `5`. The four refusals are finding 1050's, with this
  constructor's preamble in front of them — *Failed to construct 'MessageEvent':
  Failed to read the 'ports' property from 'MessageEventInit': …* — and it is
  the **sequence** that is refused first when `source` is bad too.
- **The dictionary is read out of order.** Six pairs measured: `lastEventId`
  before `origin` (either one throwing wins), `origin` before `ports`,
  `lastEventId` before `ports`, `ports` before `source`, `origin` before
  `source`; and `type` before all of them, since `new MessageEvent(bad, 5)` is
  the type's `RangeError` and not the init's `TypeError`. The order the
  dictionary is *written* in (data, origin, lastEventId, source, ports) is not
  the order the browser reads it in.

**Two sentences every constructor shares**, this engine's and not the browser's:
`Failed to execute 'MessageEvent constructor': 1 argument required, but only 0
present.` for `Failed to construct 'MessageEvent': …`, and `the init argument is
not an object.` for *The provided value is not of type 'MessageEventInit'.* —
each class naming its own dictionary, measured on `Event`, `MouseEvent`,
`CustomEvent`, `ProgressEvent`, `StorageEvent` and `HashChangeEvent`. No suite
in the tree quoted either, and both are written in the one function this phase
was already in, so they are mended here.

**The mend the landing session's `mport` page asked for.** Sitting this pull
request on a page of its own (1151 lines), the landing session lost two lines of
1151, both one case — `new MessageEvent('m', {source: frame.contentWindow})` is
made in the browser, and `source` is the frame's window, and this engine threw —
and then found a fault a page can stop the engine with:

```js
var n = 0, it = {};
it[Symbol.iterator] = function () { return { next: function () { n++; return { done: false, value: 1 }; } }; };
new MessageEvent('m', {ports: it});   // Chromium: TypeError after 1 next
                                     // here, before the mend: nothing, for ever
```

- **A frame's window is a window.** The test knew this realm's own global object
  only; `is_window` now asks the realm table (`live_realms()`) for every realm's,
  so a frame's window is taken by `source` in the constructor and in
  `initMessageEvent`, while `Object.create(window)` and a document are not.
  `view` is a `Window?` and gets the same answer.
- **The first value that is no port ends the reading.** `convert_ports` pulls one
  value at a time (`IterationCursor`) and refuses it before asking for the next,
  so an endless iterable is asked once, as in the browser, instead of being read
  to its end and hanging the process.
- **A member is branded by its interface.** `MessageEvent.prototype.ports.get
  .call(new Event('x'))` answered `undefined` where the browser throws
  `Illegal invocation`, and `MessageEvent.prototype.initMessageEvent.call(new
  Event('x'), 'a')` filled in an `Event` where the browser throws. Both are
  measured four ways: the brand comes before the argument count and before any
  conversion. `CustomEvent.prototype.detail` read on a `UIEvent` is refused for
  belonging to another interface even though a `UIEvent` has a `detail` of its
  own.
- **`source` has two noes, and they are not the same no.** An `Event` and a
  `MessageChannel` are refused by `initMessageEvent` — neither is an event target
  in this engine's prototype chains, which is where Chromium's own line falls too
  (Blink's C++ `Event` and `MessageChannel` do not derive from `EventTarget`) —
  while a `document`, an element and a `new EventTarget()` are taken there and
  refused by the constructor as *neither a Window nor MessagePort*.

**A window is the object that wears a window's hooks, not a row in a table.**
The first mend took the window of a frame by asking the realm table
(`live_realms()`) for every realm's global object, and `shutdown_realm` erases a
removed frame's realm from that table: so a page that kept a window, closed its
frame and made an event with that window — the ordinary way a frame's last
message is answered — got a `TypeError` where the browser makes the event. The
landing session's `frw` page lost that line of 17 (`main 13 differ / with it 3`,
`mended 11, LOST 1`); at this head it is `main 13 / with it 0, mended 13, LOST
0`. The table was the wrong question: `attach_window` gives a global object a
`WindowExotic` and nothing else in the engine gets one, so `is_window_object`
(`DomBindings.hpp`, beside `window_of`) answers for a window whose realm has
ended, and still refuses `Object.create(window)` (no hooks of its own) and a
`document`, an element and an `EventTarget`.

**What an event is, not the prototypes above it.** The brand this file added for
the getters and the `init…Event` methods walked the receiver's prototype chain
looking for *this realm's* interface prototype, which is not what the browser
asks: an event whose prototype a page has taken away
(`Object.setPrototypeOf(new MessageEvent('m'), null)`) is still a
`MessageEvent`, and so is one a frame's realm made. The landing session's
`brand` page (43 lines, `main` right on every one) lost 30 of them — saved
getters, saved init methods, and the same on a frame's events before and after
the frame is removed. The brand is `EventState::iface`, the interface an event
is, set where the event is made: `MessageEvent.prototype.ports.get.call(new
Event('x'))` is still an `Illegal invocation`, `UIEvent`'s `detail` still reads
on a `MouseEvent`, and a real `MessageEvent` is taken whatever its prototype and
whichever realm made it.

The measure of the mend: `mport` 1151 lines, main 502 differing and 30 with this
pull request, **LOST 0**; `init` 2940 lines, main 342 and 112, **LOST 0** (both
unmoved by the second and third mends); `frw` 17 lines, main 13 and 0, **LOST
0**; `brand` 43 lines, main 0 and 0, **LOST 0**.

**The measure.** 112 lines — the 52 of this finding's `mend` page, the 17 of
`frw` and the 43 of `brand` — in both browsers, one script, identical:
`tests/suites/1076-a-messageevents-ports-is-a-frozen-array.cpp`.

**Still open, and named so it is not mistaken for done:** the message event a
worker dispatches makes a plain array of its own at `src/js/Worker.cpp:2689`;
`require_args`'s sentence for a *method's* missing argument is still this
engine's (finding 1061's task document says why it is a task of its own);
`Illegal invocation` here names the interface it wanted and Chromium says only
the two words; and of the 30 lines of `mport` that still differ, 26 are `Proxy`
and `BroadcastChannel` not being defined at all, and four are one case where
**the standard leads and the browser does not** — an array with its own
`Symbol.iterator` given as `ports` yields that iterator's values in Web IDL, and
Blink reads the array's elements instead.
