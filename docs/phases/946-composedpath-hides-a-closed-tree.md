# A closed tree was open to `composedPath()`, a handler named itself `anonymous`, and `isTrusted` was no own property

**Phase 946, finding 946.** Three answers of one dispatch, measured
against Chromium 158 on 8 December 2026 (`tools/watch/chrome.sh`), all
in `src/js/DomEventBindings.cpp`:

| asked | here, before | Chromium 158 |
| :--- | :--- | :--- |
| `composedPath()` from a listener on the host of a **closed** shadow tree, dispatched at a `<b>` inside it | `b > #shadow-root > div > body > html > document > window` | `div > body > html > document > window` |
| `String(d.onclick)` after `d.setAttribute('onclick', '1')` | `function anonymous(event\n) {\n1\n}` | `function onclick(event) {\n1\n}` |
| `Object.getOwnPropertyNames(new Event('x'))` | *(nothing)* | `isTrusted` — an own accessor: `{"enumerable":true,"configurable":false,"get":true,"set":false}` |

The first is the one that matters: a closed tree is closed so the page
outside cannot reach into it, and `composedPath()` was handing it the
nodes anyway (the DOM's own rule: a node the current target cannot
see is left out of the path). The last is `[LegacyUnforgeable]`: `isTrusted` belongs
to the event object itself, not to `Event.prototype`.

## What changed

**1. `composedPath()` filters by what the current target can see**
(`src/js/DomEventBindings.cpp`, `visible_to_current` and the method).
For every entry of the stored path: everything that is not a node (the
window) and everything in the light is visible; a node whose root is a
**closed** shadow root — the root itself included — is visible only from
inside that same tree. The filter runs at the call, against
`state.current_target`, so the same path answers differently for a
listener on the host (the row's line: `div > body > html > document >
window`) and for one inside the tree (all of it, both engines), and an
open tree shows all of itself to its host (both engines — the two
controls the suite holds).

**2. A handler from an attribute is compiled under the attribute's name**
(`compile_handler`). It used to go through the global `Function`
constructor, which names its functions `anonymous` — and whose source
also printed `event\n)`. It now evaluates
`(function onclick(event) {\n<source>\n})` through the global `eval`,
asked indirectly so the compilation still happens in the global scope,
and `String()` reads back the slice the parser stored:
`function onclick(event) {\n1\n}`, byte for byte what Chromium prints.
A parse error in the attribute's source still reports as an uncaught
exception, as it did.

**3. `isTrusted` is defined on every event object**
(`new_event`). `event.define_accessor("isTrusted", …, undefined,
PropertyMap::Enumerable)` — enumerable, not configurable, no setter,
reading the same `trusted` flag the prototype getter read, so a dispatch
that trusts the event still shows through. The prototype's getter stays
behind it (`Object.getOwnPropertyDescriptor(Event.prototype, 'isTrusted')`
still answers a function), and every subclass instance gets the own
property from the same constructor path.

## Verification

- `tests/suites/946-composedpath-hides-a-closed-tree-and-events-name-their-parts.cpp`:
  the three lines and the two path controls, the descriptor's four
  fields, the prototype getter and the value before any dispatch. With
  all three fixes mutated out it fails at its first assertion
  (`closedHost`); restored, it passes.
- `make -j2 test` → 901 suites; conformance 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188; `make reference-diff` → 32 pages, 274
  boxes, all agree with Chromium; `check_suites` and `check_docs` clean.
- The row's fourth line (`document.createEvent('TouchEvent')`) is
  Chromium on a machine with no touch screen and is not to be followed,
  as the task file says.

## Files

- `src/js/DomEventBindings.cpp` (the three fixes).
- `tests/suites/946-composedpath-hides-a-closed-tree-and-events-name-their-parts.cpp`.

## Still open

- Nothing of the row's three lines. The fourth (the `TouchEvent` line)
  stays unfollowed by the row's own instruction: it is Chromium on a
  machine with no touch screen.
