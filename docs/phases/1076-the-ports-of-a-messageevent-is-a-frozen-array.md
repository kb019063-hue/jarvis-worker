# The ports of a `MessageEvent` is a frozen array

**Phase 1076, finding 1076.** The next thing the landing session's `init` page
named after #1061 landed. Of the 49 lines of `initMessageEvent` that page still
found wrong, every one was the same word: Chromium's `ports` array is **frozen**
and this engine's was an ordinary array — on `main` and with #1061 alike. All of
it is `src/js/DomEventBindings.cpp`.

## What was wrong

HTML §10.2.8 declares `[SameObject] readonly attribute FrozenArray<MessagePort>
ports`. This engine made a plain array in three places and a page could write to
it:

```js
var e = new MessageEvent('m');
e.ports.push(port);          // Chromium 158: TypeError; here: the array grew
e.ports[0] = 7;              // Chromium: TypeError; here: taken
Object.isFrozen(e.ports);    // Chromium: true;        here: false
```

Measuring the constructor around it turned up three more differences:

- **`source` was not converted at all in the constructor.** It was a field of
  kind *object*: anything an object would do. Chromium takes a `WindowProxy` or
  a `MessagePort` and refuses everything else, in **two sentences** that are not
  interchangeable: something that is not an event target — a plain object, a
  number, a string, a symbol — is *Failed to read the 'source' property from
  'MessageEventInit': Failed to convert value to 'EventTarget'.*, and an event
  target that is neither the window nor a port — a `document`, a `div` — is *The
  optional 'source' property is neither a Window nor MessagePort.*
- **`ports` was not converted in the constructor either** (`new
  MessageEvent('m', {ports: 5})` made an event whose `ports` was `5`), where the
  browser refuses `null`, a number and a string as a sequence, an object with no
  `Symbol.iterator`, and an entry that is not a port — the four sentences
  finding 1050 measured for `initMessageEvent`, behind this constructor's own
  preamble.
- **The dictionary is not read in the order it is written.** Chromium converts
  `lastEventId` **before** `origin`, and `ports` **before** `source`, and a page
  whose two properties both fail sees the first of those, measured six ways.

And two sentences every event constructor shares were this engine's rather than
the browser's: `Failed to execute 'MessageEvent constructor': 1 argument
required, but only 0 present.` for `Failed to construct 'MessageEvent': …`, and
`the init argument is not an object.` for `The provided value is not of type
'MessageEventInit'.` (each class naming its own dictionary).

## What changed

Four functions beside `convert_field`, each with the measurement in its comment:

| function | what it is |
| :--- | :--- |
| `is_message_port` | the transfer list's own test for a port (`MessagePortState`) |
| `convert_ports(list, who)` | `sequence<MessagePort>` and its four refusals; `who` is the sentence before them — the method names itself, the constructor names the property it was reading |
| `frozen_ports(ports)` | the array, with the cell's `frozen`, `sealed` and `extensible` set as `Object.freeze` sets them |
| `convert_message_source(realm, value)` | `MessageEventSource?`: a window or a port, then the two sentences |

`construct_event` reads `MessageEvent`'s `lastEventId`, `origin`, `ports` and
`source` itself, in the browser's order, after the loop has read `data`; its two
shared sentences are now the browser's. `fill_defaults` makes a frozen empty
array, and `initMessageEvent` converts through `convert_ports` and stores through
`frozen_ports`, so both doors give a page the same list.

## The mend the landing session asked for

The landing session tried this pull request on a new page of its own, `mport`
(1151 lines: every shape of `ports` and of `source`, every other member of the
dictionary, the same after a dispatch, and the order the members are read), and
lost **2 lines of 1151** to one case — then found a second fault a page can stop
the engine with. Four things are mended here, all measured:

| what was wrong | Chromium 158 | this engine, before the mend |
| :--- | :--- | :--- |
| a **frame's window** as `source` | made, `source` the frame's window | `TypeError: … parameter 7 is not of type 'EventTarget'` — the test knew only this realm's own window |
| an iterable given as `ports` with **no end** | `TypeError` after **1** `next` | the engine stopped: the whole iterable was read before its first value was refused |
| the `ports` getter, and every field getter, asked of a receiver that is not its interface | `TypeError: Illegal invocation` | `undefined` — `MessageEvent.prototype.ports.get.call(new Event('x'))` |
| an `init…Event` asked of a receiver that is not its interface | `TypeError: Illegal invocation`, before the argument count and before any conversion | it ran: `MessageEvent.prototype.initMessageEvent.call(new Event('x'), 'a')` filled in an `Event` |

The two that needed a new kind of test, and what the test is:

- **A window is a window whatever realm made it.** `is_window` had to learn to
  see a frame's window at all; the realm table was the first answer and the
  wrong one — see "The second mend" below.
- **`source` has two noes and they are not the same no.** A `document`, an
  element and a `new EventTarget()` are taken by `initMessageEvent` and refused
  by the constructor as *neither a Window nor MessagePort*; `Object.create
  (window)`, `{}` and a number are refused by both as *Failed to convert value
  to 'EventTarget'*; an `Event` and a `MessageChannel` are refused by both,
  because neither is an event target in this engine's prototype chains — which
  is where Chromium's own line falls too, `Event` and `MessageChannel` deriving
  from `ScriptWrappable` and not from C++ `EventTarget` in Blink. The brand asked
  for the sentence is `is_wrapped_dom_object`: the value's own prototype is an
  interface prototype of a realm, which is what `realm.make()` gives every
  wrapper and what `Object.create(window)` — its prototype *is* the window —
  does not have.
- **A field getter and every `init…Event` are branded by their interface**
  (`this_event_of`), before the argument count and before any conversion, as the
  browser checks them.

## The second mend: the window a page kept after the frame was gone

The landing session took the mended head and ran a page of its own, `frw` (17
lines: 120 frames, every third removed from the document, every fifth navigated
to `about:blank`, every seventh written anew, and each of their windows given to
a `MessageEvent` by both doors and to a `UIEvent` as its `view`; then 400 more
frames made and removed with the event made before and after the removal, a
round of 20 000 objects to make the dead realms unlikely to be the last
allocation, and the same 120 read again).

    frw: 17 lines; differ from the browser: main 13, with it 3; mended 11, LOST 1

The lost line was the mend's own. `is_window` asked the realm table, and
`shutdown_realm` (`DomBindings.cpp`) erases a realm from that table when its
frame is removed: so the window of a frame a page had closed, and still held,
was **no window any more** — `TypeError` where the browser makes the event and
gives it that window as its source. A page that keeps a window to answer the
last message it is sent is the ordinary way a frame is closed.

    var f = document.createElement("iframe"); document.body.appendChild(f);
    var w = f.contentWindow; f.remove();
    new MessageEvent("m", { source: w });   // browser: made; this engine: TypeError

The table was the wrong question, not the wrong table. What makes an object a
window is not a realm that still runs but the object's own brand: `attach_window`
(`DomWindowBindings.cpp`) gives a global object a `WindowExotic`, and nothing
else in the engine is given one. That is `is_window_object`, beside `window_of`
in `DomBindings.hpp`: a window is a window whether its realm runs or has ended,
`Object.create(window)` still fails (it wears no hooks of its own, its prototype
does), and a `document`, an element and an `EventTarget` still fail. Both doors
ask it — the constructor and `initMessageEvent` — and `UIEvent`'s `view` asks
`is_window` too, so a removed frame's window is a `view` after the removal as it
is in the browser.

| page | lines | main differ | with it differ | mended | lost |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `frw` | 17 | 13 | 0 | 13 | **0** |
| `brand` | 43 | 0 | 0 | 0 | **0** |
| `mport` | 1151 | 502 | 30 | 472 | 0 |
| `init` | 2940 | 342 | 112 | 230 | 0 |

`mport` and `init` are unmoved by the second mend, line for line: the same 30
and the same 112 differ as before it, with nothing lost. `brand` is the third
mend's page — `main` has every one of its 43 lines right, so nothing is mended
there, and this pull request lost 30 of them before that mend.

## The third mend: the receiver is the event, not the prototypes above it

The landing session's `brand` page (43 lines: `MessageEvent`, `CustomEvent`,
`UIEvent`, `MouseEvent`, `KeyboardEvent` and `FocusEvent`, each read through a
saved getter, then with the receiver's prototype set to `null` and read again;
four of them through a saved `init…Event`; and each read on an event a frame's
realm made, before and after the frame is removed).

    brand: 43 lines; differ from the browser: main 0, with it 30; mended 0, LOST 30

All 30 lost lines are one fault in the brand this phase added. `this_event_of`
walked the receiver's prototype chain looking for **this realm's** interface
prototype, and the browser asks what the object *is*: an event whose prototype a
page has taken away is still a `MessageEvent`, and so is one a frame's realm
made, whose chain carries the frame's prototypes.

    var e = new MessageEvent('m');
    var get = Object.getOwnPropertyDescriptor(MessageEvent.prototype, 'data').get;
    Object.setPrototypeOf(e, null);
    get.call(e);   // Chromium and main: null;  #1076 at 84b76f4: TypeError

The brand is `EventState::iface`, the interface an event is, set where the event
is made (`new_event`) and never after; `this_event_of` asks the class chain of
it, so `MessageEvent.prototype.ports.get.call(new Event('x'))` is still an
`Illegal invocation` and `UIEvent`'s `detail` is still readable on a
`MouseEvent`. `brand` is 43 of 43 the browser's now, and `frw`, `mport` and
`init` do not move. The suite holds those 43 lines too, after `frw`'s 17: **112
lines**, every one of them Chromium 158's.

## How it was verified

    WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch bash tools/watch/chrome.sh \
        /tmp/probe/mend.html /tmp/probe/mend.js   # 52 lines
    ./build/litebird --run-script /tmp/probe/mend.js /tmp/probe/mend.html   # the same 52

The two outputs are identical, line for line: the four ways a `MessageEvent` is
made — the constructor, the constructor given a list, `document.createEvent` and
`initMessageEvent` — each read eleven ways (`isFrozen`, `isSealed`,
`isExtensible`, the identity of two reads, the own names, the `length`
descriptor, `push`, an index write, a `length` write, `defineProperty`, and the
array after all of it); the constructor's `ports` refusals; its two `source`
sentences; the reading order; and the two shared sentences asked of `Event`,
`MouseEvent` and `CustomEvent`.

    tools/watch/try.sh --cases " => " /tmp/probe/mp/mport
    mport: 1151 lines; differ from the browser: main 502, with it 30; mended 472, LOST 0
    mport: 1151 cases; as the browser has them: main 649, with it 1121; LOST 0 case(s)
    tools/watch/try.sh --cases " | " /tmp/probe/in/init
    init: 2940 lines; differ from the browser: main 342, with it 112; mended 230, LOST 0
    init: 1034 cases; as the browser has them: main 777, with it 992; LOST 0 case(s)
    tools/watch/try.sh /tmp/probe/frw
    frw: 17 lines; differ from the browser: main 13, with it 0; mended 13, LOST 0
    tools/watch/try.sh /tmp/probe/brand
    brand: 43 lines; differ from the browser: main 0, with it 0; mended 0, LOST 0

`mport` is the landing session's page and `init` the one #1061 was held on, both
regenerated from the generators in its notes. Nothing is lost on either, and the
mend moves `init` from 142 lines differing to 112. `tests/suites/1076-a-
messageevents-ports-is-a-frozen-array.cpp` holds the 52 lines of the `mend`
page, the 17 of `frw` and the 43 of `brand` — 112 lines — as one string, every
one of them Chromium 158's. `make test`: all 998 engine test suites pass, the cross-origin suite 114
checks and 0 failures.

## What is still open

- **The 30 lines of `mport` that still differ** are three faults this engine has
  and the page records, none of them this file's: `Proxy` and `BroadcastChannel`
  are not defined at all (row 96), so their cases are a `ReferenceError` where
  the browser answers; and four lines are one case where the **standard leads
  and the browser does not** — an array with its own `Symbol.iterator` given as
  `ports` yields that iterator's values in Web IDL, and Chromium reads the
  array's elements instead (Blink's fast path for a `JSArray` in a sequence
  conversion). This engine follows the iterator; `tools/watch/try.sh`'s
  `NAME.standard` is where that belongs if the page is kept.
- **`Illegal invocation`** is `throw_illegal_invocation`'s sentence here
  (`Illegal invocation: the receiver is not a valid instance of MessageEvent`)
  where Chromium says the two words and nothing else. One function in
  `DomBindings.cpp`, and every DOM interface's brand check quotes it.
- **The message event a worker dispatches** makes its own array at
  `src/js/Worker.cpp:2689` (`event.set_property("ports", JsValue::make_array({}))`),
  so `Object.isFrozen` is false on that one. The helper is in this file's
  anonymous namespace and would have to be exported to be used there; that is a
  second file and a second claim, not a line of this one.
- **`require_args`'s sentence** for a method's missing argument is still the
  engine's (`Failed to execute 'MessageEvent.initMessageEvent': …` where
  Chromium says `Failed to execute 'initMessageEvent' on 'MessageEvent': …`).
  The constructors no longer go through it; the methods do. Named in #1061's task
  document and unchanged by this phase.
- `initKeyboardEvent`, `layerX`/`layerY`, `EventTarget.prototype.when` and the
  canvas half of row 96: open as Phase 1050 left them.

## Files

`src/js/DomEventBindings.cpp`, `src/js/DomWindowBindings.cpp`,
`include/litebird/js/DomBindings.hpp`,
`tests/suites/1076-a-messageevents-ports-is-a-frozen-array.cpp`,
`docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md`,
`AGENTS.md` (one row, under the canvas row).
