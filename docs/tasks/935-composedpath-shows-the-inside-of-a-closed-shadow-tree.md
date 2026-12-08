# `composedPath()` shows the inside of a closed shadow tree, a handler from an attribute is named `anonymous`, and `isTrusted` is no own property

What a page of the landing session found beside Phase 925's lane (8 December
2026, Chromium 158, `main` at `3b6e1d5`): 47 questions about a dispatch that
the lane's corpus does not ask (the path to the window, a dispatch from
inside a dispatch, `cancelBubble`, `returnValue`, `handleEvent`, listeners
added and removed on the way, a checkbox and a radio button under
`preventDefault`, `submit` and `reset`, `createEvent`, an `AbortSignal`, a
listener that throws). 43 are as Chromium has them. The other four:

| asked | here | Chromium |
| :--- | :--- | :--- |
| a listener on the host of a **closed** shadow tree, the event dispatched at a `<b>` in the tree, `composed`: `ev.composedPath()` | `B > shadow root > DIV > BODY > HTML > document > window` | `DIV > BODY > HTML > document > window` |
| `d.setAttribute('onclick', '…')`, then `String(d.onclick)` | `function anonymous(event ) { … }` | `function onclick(event) { … }` |
| `Object.getOwnPropertyNames(new Event('x'))` | nothing | `isTrusted` |
| `document.createEvent('TouchEvent')` | a `TouchEvent` | throws `NotSupportedError` |

The first is the one that matters: a closed tree is closed so that the page
outside cannot reach into it, and `composedPath()` hands it the nodes (DOM
§2.9, `composedPath()`: a node the current target cannot see is left out).
The last is Chromium on a machine with no touch screen, and is not to be
followed.

**Done in Phase 946** ([phase](../phases/946-composedpath-hides-a-closed-tree.md),
[finding](../findings/946-a-closed-tree-was-shown-to-composedpath.md)): the
first three lines. `composedPath()` now takes the path it stores and removes
what the current target cannot see — a closed shadow root and its contents
from outside the tree, everything from inside it and everything of an open
tree kept — evaluated at the call, so the same path answers differently for
a listener on the host and one inside. `compile_handler` compiles an
`on…` attribute's source as `function on<type>(event) { … }` through the
global `eval` (asked indirectly, so still global scope), and `String()` reads
back `function onclick(event) {\n1\n}` where the `Function` constructor gave
`function anonymous(event\n) {\n1\n}`. `new_event` defines `isTrusted` as an
own accessor of every event object — enumerable, not configurable, no
setter, reading the flag the prototype getter read — so
`Object.getOwnPropertyNames(new Event('x'))` answers `isTrusted` and the
descriptor is `{"enumerable":true,"configurable":false,"get":true,"set":false}`,
as Chromium's is. `tests/suites/946-composedpath-hides-a-closed-tree-and-events-name-their-parts.cpp`
holds the three lines and two path controls (both halves of the filter's
controls: inside the closed tree and an open tree); with all three fixes
mutated out it fails at its first assertion.

**Still open:** the fourth line — `document.createEvent('TouchEvent')`
answering a `TouchEvent` where Chromium throws `NotSupportedError` — is not
followed: the row says it is Chromium on a machine with no touch screen.

## Files

- `src/js/DomEventBindings.cpp` (`visible_to_current` and `composedPath`,
  `compile_handler`, `new_event`).

## Described in

- DOM Standard §2.9 (`composedPath()`), HTML Standard (event handlers
  named for their attribute), DOM Standard (`Event.isTrusted`,
  `[LegacyUnforgeable]`).

## Note

The suite's expected strings come from `tools/watch/chrome.sh` (Chromium
158, the package `make reference-diff` uses), 8 December 2026:
`CLOSED_HOST div > body > html > document > window`,
`CLOSED_INNER b > #shadow-root > div > body > html > document > window`,
`OPEN_HOST i > #shadow-root > div > body > html > document > window`,
`String(d.onclick) === "function onclick(event) {\n1\n}"`, and the
descriptor above. Re-run them with the same pages if the fixtures change.
