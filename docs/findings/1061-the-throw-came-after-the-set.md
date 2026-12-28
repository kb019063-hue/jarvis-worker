# The throw came after the set

**Finding 1061.** Measured on Chromium 158, 10 December 2026, with
`tools/watch/chrome.sh`; one page, 33 answers, printed identically by the
browser and — after this phase — by `build/litebird`. Found by the landing of
#1050, on Junco's page, which counted 313 lines, 194 mended and **30 LOST**.

**The one that changes what a program does: an `init…Event` that throws has
already changed the event.** A page that builds an event, tries to fill it in,
catches the browser's `TypeError` and keeps the event has the event the browser
left; #1050 handed it a different one. Six fields, thirty readings:

```
e = new MessageEvent('old', {data: 'old', origin: 'old', lastEventId: 'old'})
e.initMessageEvent('new', true, true, 'data', 'origin', 'id', null, null)   // throws
  Chromium 158, and main before #1050:   e.type 'old'  bubbles false  cancelable false
                                         e.data 'old'  origin 'old'  lastEventId 'old'
  #1050 as it landed:                    'new', true, true, 'data', 'origin', 'id'
```

The rule it breaks is WebIDL's, not an event's: every argument is converted
before the operation's body runs, so a conversion that throws throws *instead
of* the call. The order is observable and this phase holds to it — a `type`
whose `toString` throws is the `RangeError` a page sees even when `ports` would
have refused the call too.

**What the measurement separated, that #1050's own suite could not:**

- **A boolean position cannot throw.** Passing `{toString: …, valueOf: …}` (both
  throwing) as `bubbles` or `cancelable` is *not* an error in Chromium: those
  are booleans, the conversion is truthiness, and the call completes. A suite
  that used one object for every position would have got this wrong in both
  directions.
- **`data` is `any` and cannot throw either.** Its own object is kept as it is,
  `toString` and all.
- **`source` is an `EventTarget?`.** A number and a plain object are refused
  (*parameter 7 is not of type 'EventTarget'*); a **document** is taken, and so
  is the window. A test that only asked about the window would have written
  down "a window or a port" — which is what the Web IDL type *looks* like it
  says.
- **`view` is a `Window?`.** A document is refused (*parameter 4 is not of type
  'Window'*) and a number is; a window is taken. `relatedTarget` meanwhile is an
  `EventTarget?` and takes the document.
- **`initUIEvent` and `initMouseEvent` required no argument.** With none,
  Chromium throws *1 argument required, but only 0 present* for all five
  initialisers; these two accepted the call and wrote `'undefined'` as the type.
- **The dispatching rule comes after the conversions.** A call on an event that
  is being dispatched changes nothing, and *still throws* for an argument that
  fails to convert.

**The measure.** 33 lines, both browsers, one script, identical: `tests/suites/
1061-an-init-event-converts-every-argument-before-it-sets-one.cpp`. Each line
carries the event's fields before and after the call, so the thirty readings
are the lines where the two halves differ — there are none left.

**Still open, and named so it is not mistaken for done:** the sentence a missing
argument gets is `require_args`'s (`DomBindings.cpp`), which writes
`Failed to execute 'MessageEvent.initMessageEvent': 1 argument required, but
only 0 present.` for every method in the file where Chromium writes
`Failed to execute 'initMessageEvent' on 'MessageEvent': …`. It predates this
phase and every suite that quotes one would move with it; the suite here prints
the error's name only.
