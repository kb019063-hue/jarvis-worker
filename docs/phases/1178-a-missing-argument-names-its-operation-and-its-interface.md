# A missing argument names its operation and its interface

Phase 1178. Fixes the two sentences of finding
[1178](../findings/1178-the-sentence-named-neither-the-operation-nor-its-interface.md)
and the plain `ports` array of the event a worker dispatches. The row is
task [1076](../tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md),
whose three named open items this phase takes; the row stays open for the
rest of its list.

## The change

- `require_args` (`src/js/DomBindings.cpp`) formats the browser's two
  shapes. A dotted `what` is a method of its interface: `Failed to execute
  'insertRule' on 'CSSStyleSheet': 1 argument required, but only 0
  present.` A bare `what` is a constructor that names itself: `Failed to
  construct 'File': 2 arguments required, but only 0 present.` The counts
  and the plural they pick (`1 argument`, `2 arguments`) were already the
  browser's.
- The fourteen method call sites that passed a bare name now pass
  `Interface.method`. Six name `Window` (`atob`, `btoa`,
  `getComputedStyle`, `matchMedia`, `postMessage`,
  `requestIdleCallback`), two name `CSSStyleSheet` (`insertRule`,
  `deleteRule`), one names `CanvasRenderingContext2D` (`createPattern`),
  and five name the receiver's own interface at the call site:
  `querySelector`/`querySelectorAll` (a document, an element, a fragment
  or a shadow root — the shadow root answers `DocumentFragment` in the
  browser too) and `setCustomValidity`/`setSelectionRange`/`setRangeText`
  (`html_interface_for_tag`). The constructor sites keep their bare names
  and gain the `construct` sentence through the one function. The one
  string that said `"MutationObserver constructor"` is `"MutationObserver"`.
- `throw_illegal_invocation` throws the two words. Its callers keep the
  interface they check; it is not in the sentence.
- `frozen_ports` is out of `DomEventBindings.cpp`'s anonymous namespace,
  declared in `DomBindings.hpp`, and `Worker.cpp` uses it for the event a
  worker's `postMessage` dispatches, where the array was plain.

## Measured

Chromium 158 for every sentence above (the table of the finding), and the
eleven readings of a dispatched `ports`, which are the frozen line the
suite of Phase 1076 pins for a constructor's. The suite
`1178-a-missing-argument-names-its-operation-and-its-interface.cpp` holds
all of it: fourteen sentence lines and the worker's frozen array.

Two of the sentences the trial page asked for were left where they are,
on purpose: `structuredClone()` with no argument throws nothing here at
all (its arity is checked nowhere — a gap of the global builtins, not of
`require_args`), and `structuredClone`'s own two failure sentences in
`BuiltinsObject.cpp` (`Failed to execute 'structuredClone': transfer in
Options can not be converted to sequence.`) are that family's, which this
phase does not touch.

## Not lost

`make -j2 test` green (1,057 suites). The suites that printed an error's
name only where a sentence would have moved (Phases 1061 and 1076) still
answer as they did; their comments now point here.
