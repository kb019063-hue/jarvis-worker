# One value behind two doors, and four names a page could not see

**Finding 1050.** Measured on Chromium 158, 10 December 2026, with
`tools/watch/chrome.sh`; one page, thirteen answers, printed identically by
the browser and — after this phase — by `build/litebird`.

**The one that changes what a program does: `isTrusted` had a second door.**
DOM §2.2 makes `Event.isTrusted` `[LegacyUnforgeable]`. Finding 946 read that
as "an own accessor on each event", added one, and left the getter that had
always been on `Event.prototype` where it was. So this engine answered:

```
Object.getOwnPropertyDescriptor(Event.prototype, 'isTrusted').get   // a function
'isTrusted' in Object.create(Event.prototype)                       // true
class E extends Event { read() { return super.isTrusted; } }        // a value
```

where Chromium answers `undefined`, `false`, and `undefined` — `super` reads
the *prototype*, and the prototype does not have the name. A library that
walks `Event.prototype` to see what an event offers found one more name here
than the browser had, and the name it found was the security-relevant one:
a page can define `Event.prototype.isTrusted` with `defineProperty` in the
browser and cannot make an event report `true`; here the story was told
twice, and the story that mattered was the prototype's.

**The four that a page could not reach at all.** `MessageEvent.prototype`
had 6 of the browser's 8 names, `UIEvent.prototype` 5 of 7, `MouseEvent`
22 of 26, `KeyboardEvent` 17 of 18. The missing ones are not decoration:

- **`initMessageEvent`** is how code that has held a `MessageEvent` since
  before it was dispatched fills it in — the same shape as `initEvent`, and
  the reason `me.initMessageEvent(...)` was a `TypeError` on every page that
  used it. Its port list is the only argument with a conversion: a
  `sequence<MessagePort>` refuses anything else, and each refusal is a
  `TypeError` whose sentence the browser prints and this engine now prints
  too — four different sentences, which the seven measured values separate.
- **`userActivation`** is `null` on an event a page built and a
  `UserActivation` on one the browser dispatched. Having no name for it made
  `'userActivation' in e` false, which is what a feature test reads.
- **`sourceCapabilities`** and **`pseudoTarget`** are `null` on a
  constructed event in both engines; what the browser puts there (an
  `InputDeviceCapabilities`, the pseudo-class's element) is not a value this
  engine can make, and answering `null` is the whole of what a page can
  observe.
- **`fromElement`/`toElement`** are UI Events §3.5's aliases for
  `relatedTarget`, and they are asymmetric in a way the spec's table does
  not make obvious: `mouseout` is the only type whose `toElement` is the
  related target, and every type but `mouseout` puts it in `fromElement`.
  Measured four ways, not read off the table.

**The measure.** Six prototype counts and seventeen answers, both browsers,
one script: 22 / 8 / 7 / 24 / 17 where the browser has 22 / 8 / 7 / 26 / 18,
and the seventeen lines equal — including WebIDL's four sentences for the
eighth argument of `initMessageEvent` (`undefined` is empty; a non-object is
*cannot be converted to a sequence*; an object with no callable
`Symbol.iterator` is *must have a callable @@iterator*; an entry that is not a
port is *Failed to convert value to 'MessagePort'*). `make test` holds them as
`tests/suites/1050-the-event-interfaces-keep-their-members.cpp`.

**What a suite had already written down wrong.** `tests/suites/946-…cpp`
asserted `typeof Object.getOwnPropertyDescriptor(Event.prototype,
'isTrusted')` was `function` — the shape finding 946 left, not the shape the
browser has. That assertion encoded the leftover, so the phase that removed
the leftover had to change it; the suite now asks for `undefined`, which is
the answer both browsers give.

**Left open, and why:** `layerX`/`layerY` (no standard, and a layer this
engine does not name — a guess for a real event); `initKeyboardEvent`
(Chromium's legacy initialiser reads `location` and half of its modifier
string and ignores `key`, `repeat` and the other half — one run is not
enough to state the rule, and a rule stated wrongly is worse than a name
missing); `EventTarget.prototype.when`; `DOMException`'s three prototype
getters and `ImageData.prototype.pixelFormat`, both in
`src/js/DomBindings.cpp`, which #924 and #1024 already change.
