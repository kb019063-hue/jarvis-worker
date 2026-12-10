# Finding 997 — The worker realm had no Event family to name

- **Phase:** [997 — A worker realm exposes the event family](../phases/997-a-worker-realm-exposes-the-event-family.md)
- **Task:** [WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md)
- **Date:** 2026-12-09

## Root cause

Window is a `[Global]` interface: `attach_window` moves every member of its setup — the interface constructors among them — onto the global object, which is how a page realm comes to have `Event`, `EventTarget` and the event classes as global names. A realm built with no document never runs `attach_window`. Its setup defines its engine globals directly, and the event family was not in that list.

The interface registry is process-wide (`dom::find_interface`, filled by `register_event_interfaces`), and a realm builds an interface object lazily the first time `Realm::proto`/`Realm::ctor` asks — whatever realm it is. That is why Phase 756 could link `WebSocket.prototype` to the worker realm's EventTarget.prototype object while the binding still did not exist: the object was there, the name was not. A worker's `typeof Event` was `"undefined"`, `new Event('ping')` and `ws instanceof EventTarget` threw `ReferenceError`, and the `self` mirror had nothing to mirror.

The page-realm answers were right all along; what was missing was the worker realm's copy of the names. The defect was one of exposure, not of the event machinery — which is realm-parameterized (`construct_event(Realm&…)`, per-realm listener stores) and needed no change.

## The fix

`JsInterpreter`'s no-document install defines the seven names from the realm's own interface objects: `Event`, `EventTarget`, `CustomEvent`, `MessageEvent`, `ErrorEvent`, `CloseEvent`, `PromiseRejectionEvent` (`src/js/JsInterpreter.cpp`), and `Worker.cpp` mirrors them onto `self` the way it mirrors `OffscreenCanvas` and `Path2D`. UIEvent and its subclasses stay page-only — their `view` field names a window a worker realm does not have, and the reference exposes them on Window only.

Why these seven: they are the event classes a DedicatedWorkerGlobalScope exposes. Node v22.22.3 has the first four on both the main thread and `worker_threads`; the three browser classes have no Node counterpart and are held to the page realm's answers, which the suite requires the worker to match segment for segment.

## Bite proof

On the pre-phase engine the suite's shared probe fails twice over: the worker's first segment reads `undefined` for `Event` and `EventTarget`, and the `self` mirror probes answer `"undefined"`. The page's eleven segments were recorded before the change and are unchanged by it.
