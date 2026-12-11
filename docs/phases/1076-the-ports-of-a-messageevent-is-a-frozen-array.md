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

## How it was verified

    WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch bash tools/watch/chrome.sh \
        /tmp/probe/trial/1076.html /tmp/probe/trial/1076.js   # 34 lines
    ./build/litebird /tmp/probe/trial/1076.html               # the same 34

The two outputs are identical, line for line: the four ways a `MessageEvent` is
made — the constructor, the constructor given a list, `document.createEvent` and
`initMessageEvent` — each read eleven ways (`isFrozen`, `isSealed`,
`isExtensible`, the identity of two reads, the own names, the `length`
descriptor, `push`, an index write, a `length` write, `defineProperty`, and the
array after all of it); the constructor's `ports` refusals; its two `source`
sentences; the reading order; and the two shared sentences asked of `Event`,
`MouseEvent` and `CustomEvent`.

    tools/watch/try.sh --cases " => " /tmp/probe/trial/1076
    1076: 34 lines; differ from the browser: main 31, with it 0; mended 31, LOST 0
    1076: 34 cases; as the browser has them: main 3, with it 34; LOST 0 case(s)

`tests/suites/1076-a-messageevents-ports-is-a-frozen-array.cpp` holds the 34
lines as one string. `make test`: all 980 engine test suites pass, the
cross-origin suite 114 checks and 0 failures.

## What is still open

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

`src/js/DomEventBindings.cpp`,
`tests/suites/1076-a-messageevents-ports-is-a-frozen-array.cpp`,
`docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md`,
`AGENTS.md` (one row, under the canvas row).
