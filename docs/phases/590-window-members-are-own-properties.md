# Phase 590 — the Window interface's members are own properties of the window

Task: the Phase 436 row's remaining clause — `delete globalThis.document`
answered `true` and `document` still resolved; finding 590; agent Sorrel.

## What was wrong

Phase 436 closed the environment record's side of §9.1.1.4 and left one clause
open, quoted verbatim from its row:

> **Still open:** `delete globalThis.document` answers `true` and `document`
> still resolves — the property and the binding come apart, because a page
> global is attached by `dom::attach_window` rather than by this environment
> record.

A page's names lived in two places at once. `dom::attach_window` ran the
Window interface's setup into `Window.prototype`, so every interface member —
`alert`, `print`, `history`, `document`, `closed` — was an accessor or method
of the prototype; the global scope *also* held `globalThis`, `self`, `window`
and the page `document` as bindings of the record. The delete of a name
removed the binding and answered `true`, and the prototype kept answering the
name: the property and the binding had come apart, exactly as the clause said,
just one layer further along the chain than the clause's author looked.

## What changed

Four files; the suite is
`tests/suites/590-window-members-are-own-properties.cpp`.

1. **The members moved onto the window (Web IDL §3.6.3).** `attach_window`
   now walks the prototype the setup built, moves every member — getter,
   setter and attributes intact, except the prototype's own `constructor` and
   `@@toStringTag` — into the window's property table, and erases the
   prototype's. `Window.prototype` answers `["constructor"]` and nothing
   else, which is what jsdom answers. A realm whose object was cleared by
   navigation re-runs the setup into a rooted scratch prototype and moves
   from there, so a navigated window gets a fresh set.
2. **The record keeps none of it.** The init tail no longer defines
   `globalThis`, `self`, `window` or the page `document` into the global
   environment record, and `attach_window` takes the first three back out.
   `JsEnvironment` holds the window object itself (`set_global_object`), so
   the host's `env.get` reads script `var`s off the object as before, and
   `environment_trace` marks what it holds. `globalThis` is an own data
   property of the object — §19.1.5's `{writable: true, enumerable: false,
   configurable: true}` — so `delete globalThis.globalThis` answers `true`
   and `Object.getOwnPropertyDescriptor` finally sees it.
3. **§7.2.2's four [LegacyUnforgeable] members keep their attributes minus
   the Configurable bit.** `window`, `document`, `location` and `top` are own
   accessors with `{enumerable: true, configurable: false}` — jsdom's exact
   shapes — so `delete globalThis.document` answers `false`, the assignment
   `globalThis.document = 5` refuses (a `TypeError` in strict code), and the
   name answers through the same accessor it answered through before. The
   other members are own and configurable: `delete globalThis.alert` answers
   `true` and the name is gone.
4. **A script's declaration takes a moved member's name over.** The var
   hoist replaces an entry carrying the new `PropertyMap::FromGlobalInterface`
   bit, which the move stamps on every entry it brings over (§8.1.1.6.1: a
   `var` replaces a configurable own property whatever kind it is). Without
   this the interface's no-op `print` stub shadows the test262 harness's
   `var print` prelude and every async test goes silent — see the finding.
5. **The cross-origin own-property answer is the exposed table.**
   `has_own_property` asked the raw property map before `WindowExotic::has`,
   so a cross-origin window's own `document` — an own accessor the move
   created — answered `hasOwnProperty(w, 'document')` with `true` where
   §7.2.3.5 keeps the cross-origin own set to the exposed table. The exotic's
   `has` runs first now, and the map is refused outright for a cross-origin
   object; `tests/cross_origin_windows.cpp` (114 checks) holds the
   assertion.
6. **The document's script object is held by the interpreter**
   (`m_document_object`). The `document` binding was what rooted the
   document's wrapper cell; the collector's walk of that cell is what kept
   every element wrapper — and with one, every listener table — answerable.
   The finding has that chase.

## What was measured

- `make test` → **620 suites**, 114 cross-origin checks; the new suite is red
  at `590-window-members-are-own-properties.cpp:32` on the unmodified tree
  (the prototype still lists every member) and green here.
- test262 at the pinned `2e58f87d8350`: **15,390/15,686** — the same count
  `origin/main` answers, 0 lost; the first cut of the var rule answered
  **13,087**, which is how the `print` prelude made itself known.
- js-conformance **1153/1158**, dom-conformance **678/678**,
  url-conformance **1188/1188**, xml-conformance **1718/1718**,
  `make wpt` **9570/9824** — all as `origin/main` answers.
- `tests/cross_origin_windows.cpp` → **114 checks, 0 failure(s)** — the
  `hasOwnProperty(w, 'document')` assertion is the one the first cut failed.
- diff-trees 1500/1500 (seed 20261110); check_numbers 0 failures.
- The jsdom-oracle battery (descriptors, deletes, var collisions, the
  `globalThis` shape) was probed against jsdom 29 before it became the
  suite's assertions.

## Still open

- The four unforgeable members are replaced by a script `var` (jsdom answers
  the same), where §8.1.1.6.1's CreateGlobalVarBinding would leave a
  non-configurable own property alone. The engine's Node-shaped global scope
  is the house choice; the finding records the divergence.
- `Window.prototype` carries no `@@toStringTag` because the interface setup
  never defined one; Web IDL §3.6.3 lists it alongside `constructor`. The
  prototype answers `["constructor"]` here and `["constructor",
  "@@toStringTag"]` on a browser — cosmetic, and unmeasured.
