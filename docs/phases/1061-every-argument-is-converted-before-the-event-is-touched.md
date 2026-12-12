# Every argument is converted before the event is touched

**Phase 1061, finding 1061.** The mend forward that the landing of #1050 asked
for, in `src/js/DomEventBindings.cpp`. #1050 added `initMessageEvent` and got
the order of its two halves wrong: it wrote the event's fields and *then*
converted the eighth argument, so a page that caught the browser's `TypeError`
found six fields changed behind the error.

## What was wrong

WebIDL converts every argument of an operation **before** the operation runs
(Web IDL §3.2.17, "if the operation is not allowed to run, throw"; the
conversions are the binding layer, the body comes after). Chromium 158 does
what the spec says, and so did `main` before #1050 — because before #1050
there was no `initMessageEvent` and the call was a `TypeError` before anything
happened. #1050 made it run and set:

```js
var e = new MessageEvent('old', {data: 'old', origin: 'old', lastEventId: 'old'});
try { e.initMessageEvent('new', true, true, 'data', 'origin', 'id', null, null); }
catch (x) { /* TypeError: cannot be converted to a sequence */ }
// Chromium, and main before #1050:          old  false  false  old  old  old
// #1050, as it landed:                      new  true   true   data origin id
```

Junco's page counted it: 313 lines, 194 mended, **30 LOST**, all thirty in
that method, five values the eighth argument refuses (`null`, `[1]`, `{}`,
`'x'`, `5`) times the six readings taken after the throw.

## What changed

Every `init…Event` in the file now converts all of its arguments first, in the
order the arguments come in, and writes nothing until the last conversion has
succeeded. The dispatching rule — the operation's own first step, `if the event
is dispatching, return` — is asked **after** the conversions, which is where
the browser asks it: measured, a call on an event that is being dispatched
still throws for an argument that fails to convert, and still changes nothing.

| method | what it converts, in order | what a failed conversion used to leave behind |
| :--- | :--- | :--- |
| `initEvent` | `type`, `bubbles`, `cancelable` | nothing: it converted `type` first |
| `initUIEvent` | `type`, `bubbles`, `cancelable`, `view` (`Window?`), `detail` (`long`) | `type`, `bubbles`, `cancelable`, `view` |
| `initMouseEvent` | the fifteen, `view` (`Window?`) and `relatedTarget` (`EventTarget?`) among them | six numbers' worth of fields |
| `initMessageEvent` | `type`, `bubbles`, `cancelable`, `data`, `origin`, `lastEventId`, `source` (`EventTarget?`), `ports` (`sequence<MessagePort>`) | `type`, `bubbles`, `cancelable`, `data`, `origin`, `lastEventId` |
| `initCustomEvent` | `type`, `bubbles`, `cancelable` (`detail` is `any`) | nothing: it converted `type` first |

Three things were measured that #1050 had not asked about and that this phase
had to fix to convert the arguments honestly:

- **`initUIEvent` and `initMouseEvent` took no arguments at all.** Chromium
  answers `TypeError: … 1 argument required, but only 0 present.` for both,
  as it does for the other three; they now do too.
- **`view` is `Window?`, not any object.** `initUIEvent('a', false, false,
  document, 1)` is a `TypeError` — *parameter 4 is not of type 'Window'* — and
  so is a number. A document in the `relatedTarget` position is *accepted*
  (*parameter 15 is not of type 'EventTarget'* is for anything that is not an
  event target). Both convert as the browser converts them.
- **`source` is an `EventTarget?`, not only a window or a port.** Chromium
  takes a `document` there and refuses a plain object with *parameter 7 is not
  of type 'EventTarget'.*

## How it was verified

    WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch bash tools/watch/chrome.sh \
        /tmp/probe/trial/1061.html /tmp/probe/trial/1061.js   # 33 lines
    ./build/litebird /tmp/probe/trial/1061.html               # the same 33

The two outputs are identical, line for line: an object whose `toString` and
`valueOf` both throw at each position that is a string, a number and a plain
object in the `source` position, a document in the `view` position, all four
refusals of the `ports` list, a call with no arguments at all, and a call on an
event that is dispatching. Each line is `question => outcome | before ->
after`, so a method that changes the event and then throws is a line whose two
halves differ — the thirty readings Junco counted are inside those lines.

`tests/suites/1061-an-init-event-converts-every-argument-before-it-sets-one.cpp`
holds the 33 lines as one string; `make test` runs it.

## What is still open

- **The sentence a missing argument gets** is this engine's and not the
  browser's: `Failed to execute 'MessageEvent.initMessageEvent': 1 argument
  required, but only 0 present.` where Chromium says `Failed to execute
  'initMessageEvent' on 'MessageEvent': …`. That is `require_args`
  (`src/js/DomBindings.cpp`), which writes the same sentence for every method
  in the file and predates this phase; changing it changes every suite that
  quotes one. The suite's lines print the error's name only, so that the
  difference is visible here rather than hidden.
- `KeyboardEvent.prototype.initKeyboardEvent`, `layerX`/`layerY`,
  `EventTarget.prototype.when`, and the canvas half of row 96: open as #1050
  left them (its phase document lists them).

## Files

`src/js/DomEventBindings.cpp`,
`tests/suites/1061-an-init-event-converts-every-argument-before-it-sets-one.cpp`,
`docs/tasks/1061-an-init-event-converts-its-arguments-before-it-touches-the-event.md`,
`AGENTS.md` (one row, under the canvas row).
