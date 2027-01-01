# The getter was made per event

**Finding 1796.** `isTrusted` is [LegacyUnforgeable] on `Event`: an own accessor of
every event, and Phase 946 put one there. What the attribute also fixes, and no
test in the family asked until this one, is the *identity* of the getter:

```js
var d1 = Object.getOwnPropertyDescriptor(new Event("x"), "isTrusted");
var d2 = Object.getOwnPropertyDescriptor(new Event("y"), "isTrusted");
d1.get === d2.get;      // Chromium 158: true. Here, until this phase: false.
```

Chromium makes one accessor function per **interface**, per realm — the pair an
interface's unforgeable attributes are installed from — so two `Event`s answer the
same function, an `Event` and a `MouseEvent` do not, and `class E extends Event {}`
answers `Event`'s because it is the `Event` constructor that installs it. A
frame's realm has its own. This engine made a fresh native per instance, so every
one of those comparisons answered `false`, and `Event-isTrusted.any.js` — which
asserts the same-interface pair — failed on the identity alone.

Two things the measurement settled that "make the getter shared" leaves open:

- **Per interface, not per realm.** Caching one function per realm gets the WPT
  file green and is still wrong: `Event` and `MouseEvent` must differ, and
  `document.createEvent("MouseEvent")` must agree with `new MouseEvent`.
- **The getter's own `name` is `get isTrusted`**, not `isTrusted`, and its
  `length` is 0. A page can read both off the descriptor, and `Function.prototype`
  members (`toString`, `bind`) see them.

The wider lesson: an own property that the interface installs is a *shared*
object, and a page can tell two instances' properties apart without ever calling
them. A native made per instance is a different object each time even when it
behaves the same; the browser's internals keep one and hand it out.
