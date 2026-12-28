# Finding 987 — A worker realm had no Event or EventTarget binding to name

- **Phase:** [987 — Event and EventTarget are worker globals](../phases/987-event-and-eventtarget-are-worker-globals.md)
- **Task:** [WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md)
- **Date:** 2026-12-10

## Root cause

Window is a `[Global]` interface: `attach_window` moves every member of its setup — the interface constructors among them — onto the global object, which is how a page realm comes to have `Event` and `EventTarget` as global names. A realm built with no document never runs `attach_window`. Its setup defines its engine globals directly, and the base event pair was not in that list.

The interface registry is process-wide (`dom::find_interface`, filled by `register_event_interfaces`), and a realm builds an interface object lazily the first time `Realm::proto`/`Realm::ctor` asks — whatever realm it is. That is why Phase 756 could link `WebSocket.prototype` to the worker realm's `EventTarget.prototype` object while the binding still did not exist: the object was there, the name was not. A worker's `typeof Event` was `"undefined"`, `new Event('ping')` and `ws instanceof EventTarget` threw `ReferenceError`, and the `self` mirror had nothing to mirror.

The page-realm answers were right all along; what was missing was the worker realm's copy of the names. The defect was one of exposure, not of the event machinery — which is realm-parameterized (`construct_event(Realm&…)`, per-realm listener stores) and needed no change.

## The fix

`JsInterpreter`'s no-document install defines `Event` and `EventTarget` from the realm's own interface objects (`src/js/JsInterpreter.cpp`), and `Worker.cpp` mirrors them onto `self` the way it mirrors `OffscreenCanvas` and `Path2D`.

Phase 997 (PR `#997`) landed a superset of this fix — the full event family in the same two locations — and merged into `main` first. The merge conflict in `src/js/JsInterpreter.cpp` and `src/js/Worker.cpp` was resolved by taking `#997`'s version, so the source files on this branch carry no change beyond what `#997` already put on `main`. What `#987` contributes is the focused regression suite `tests/suites/987-event-and-eventtarget-are-worker-globals.cpp`.

## Bite proof

On the pre-phase engine the suite's worker-realm checks fail with `ReferenceError`: the worker's `typeof Event` is `"undefined"`, `new Event('ping')` throws, and `ws instanceof EventTarget` cannot name the global. The page realm's answers were correct before and after the change.
