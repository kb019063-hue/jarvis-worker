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

**Still open:** the first three lines.
