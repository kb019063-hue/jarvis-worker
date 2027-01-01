# An event's `isTrusted` getter is one function per interface

**Phase 1796.** `isTrusted` is an own accessor of every event, and this engine made
a fresh getter for each event. Chromium 158 makes one per **interface** per realm,
which a page can see with `Object.getOwnPropertyDescriptor`: two `Event`s answer
the same function, an `Event` and a `MouseEvent` do not, a subclass shares its
base interface's, and a frame's realm has its own. `dom/events/Event-isTrusted.any.js`
asks it (`desc1.get === desc2.get`) and the word `is-trusted-not-an-own-accessor`
leaves the listing.

ROADMAP.md wave 7 row 37, "the rest of web-platform-tests is vendored and run
family by family". [Phase 1440](1440-the-dom-events-family-is-vendored-run-and-measured.md)
vendored `dom/events`; this is one of the words it landed with, and the listing's
text for it — "`isTrusted` should be an own accessor of the instance the UA
created; `Object.getOwnPropertyDescriptor(new Event(''), 'isTrusted')` is
`undefined` here because the engine puts it on the prototype" — had been describing
the state Phase 946 fixed, which is why it read as done. Finding:
[1796](../findings/1796-the-getter-was-made-per-event.md).

## What was wrong

`new_event` in `src/js/DomEventBindings.cpp` called `js_make_native("isTrusted",
0, …)` for every event it made and defined that result as the own accessor. The
value read correctly — `this_event().trusted` — and every other property of the
descriptor matched the browser (enumerable, not configurable, no setter), so
nothing but the identity differed.

## What changed

- `EventsPart` holds the getters the realm's interfaces carry, keyed by interface
  name, and marks them in `trace`.
- `new_event` takes the one for its interface, making it on first use, and names
  it `get isTrusted` — the name Chromium's function reports, which was the second
  difference the suite found.

## Verification

- `python3 tools/conformance/run_wpt.py --filter dom/events/Event-isTrusted`:
  **1 of 1**, off the listing. The family reads **618 of 869 in 179 files, 251
  listed, 0 unlisted**; the word `is-trusted-not-an-own-accessor` and its row in
  `tests/wpt/README.md`'s table are gone.
- `python3 tools/conformance/run_wpt.py` over the whole pin: **20,329 of 20,856
  in 521 files, 527 listed, 0 fail and not listed** — main's 20,328 and 528 with
  this phase's one (`WPT_FLOOR` 20,328 → 20,329).
- `tests/suites/1796-an-events-is-trusted-getter-is-one-function-per-interface.cpp`:
  19 lines, **identical through `tools/watch/chrome.sh` and through
  `build/litebird`** before the suite was written — the descriptor's four flags,
  the getter's `name` and `length`, eight same-interface and cross-interface
  pairs (including `createEvent`, two subclasses and `Reflect.construct(Event, …,
  MouseEvent)`), a frame's realm against the page's, the reads, the failed
  `delete`, and the prototype's 22 names against the instance's one.
- `make dom-conformance`: 678/678. `make diff-events`: ledger exact, 0
  disagreements.

## Still open

Nothing of this word. What the suite measured and this phase did not take: an
unforgeable attribute's *setter* — Chromium's descriptor has `set: undefined`
and so does this engine's — and any other own accessor an interface installs, of
which the event table has this one only.
