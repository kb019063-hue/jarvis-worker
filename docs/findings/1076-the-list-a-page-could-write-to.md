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

**The measure.** 34 lines, both browsers, one script, identical: `tests/suites/
1076-a-messageevents-ports-is-a-frozen-array.cpp`.

**Still open, and named so it is not mistaken for done:** the message event a
worker dispatches makes a plain array of its own at `src/js/Worker.cpp:2689`; and
`require_args`'s sentence for a *method's* missing argument is still this
engine's (finding 1061's task document says why it is a task of its own).
