# Phase 997 — A worker realm exposes the event family

- **Finding:** [997 — The worker realm had no Event family to name](../findings/997-the-worker-realm-had-no-event-family.md)
- **Task:** [WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md) (row 87)
- **Suite:** `tests/suites/997-a-worker-realm-exposes-the-event-family.cpp`
- **Pull request:** `#997`
- **Date:** 2026-12-09

## What changed

### 1. The no-document install (`src/js/JsInterpreter.cpp`)

A realm with no window — a worker, a script run on its own — builds its global scope in `JsInterpreter`'s setup, where the `if (!m_document)` block has defined by name the interfaces a script needs since fetch and the codecs: `URL`, `URLSearchParams`, `Blob`, `File`, `OffscreenCanvas`, `Path2D`, `ImageData`. The event family was not among them. `Event` and `EventTarget` existed only as page globals — members the Window setup hands to `attach_window` — so in a worker `typeof Event` was `"undefined"`, and although `WebSocket.prototype` already reached the realm's own EventTarget.prototype object (Phase 756 asks `dom::current_realm().proto("EventTarget")` when it builds the prototype, and a realm builds interface objects lazily whatever realm it is), the name `EventTarget` resolved to nothing: `ws instanceof EventTarget` and `new Event('ping')` both threw `ReferenceError` in a worker.

The block now defines the seven constructors a DedicatedWorkerGlobalScope exposes, each as `dom_realm.ctor(name)` — the realm's own interface object, built by the same per-realm machinery Phase 173 used for `Request`/`Headers`/`Response` "across pages, Workers, and VM":

- `Event` and `EventTarget`, the base pair every event-target interface inherits;
- `CustomEvent`, `MessageEvent`, `ErrorEvent`, `CloseEvent`, `PromiseRejectionEvent` — the event classes of a worker scope.

UIEvent and its subclasses (MouseEvent, KeyboardEvent, FocusEvent, …) stay page-only: their fields name a `view` window a worker realm does not have, and the reference exposes them on Window only. The names are defined inside the setup, before the pass that marks what came from the engine, so they answer as engine globals the way everything else the block defines does.

### 2. The `self` mirror (`src/js/Worker.cpp`)

The worker's `self` object mirrors the scope's engine globals by hand (`fetch`, `Request`, `Worker`, `WebSocket`, `OffscreenCanvas`, `Path2D`, `ImageData`); the event family joins the mirror the same way, so `self.Event === Event` and `self.MessageEvent === MessageEvent` hold. The reference's `self` is the WorkerGlobalScope itself, so "the scope's names are also on `self`" is the engine's own shape for that.

### 3. What did not change

Worker message delivery keeps the hand-built event objects it has built since before Phase 187: a delivered `message` event is not a `MessageEvent` instance in a worker, as it was not before. What this phase gives the worker realm is the ability to *construct* and *name* the family — the delivery path is another piece of work and was not touched.

## Oracle

`tests/suites/997-a-worker-realm-exposes-the-event-family.cpp` holds the engine to the page as the control: one eleven-segment probe — the `typeof` of the seven names; a constructed `Event`'s fields; `bubbles`/`cancelable` with `preventDefault`'s answer on a cancelable and a non-cancelable event; `CustomEvent`'s `detail`; `MessageEvent`'s `data`/`origin`/`lastEventId`; `ErrorEvent`'s `message`/`lineno`; `CloseEvent`'s `wasClean`/`code`/`reason`; `PromiseRejectionEvent`'s `promise`/`reason`; a plain `EventTarget`'s `addEventListener` and `dispatchEvent` with target/currentTarget identity; the `WebSocket` prototype chain; `new WebSocket(...)` answering `instanceof EventTarget` — is evaluated in the page and inside a classic `data:`-URL worker, and the two answers must be equal. The worker also answers the `self` mirrors the page has no counterpart for. On the pre-phase engine the worker's `typeof Event` is `"undefined"`, the equality fails, and the mirrors are `"undefined"`.

## Verification

- `make -j2 all && make -j2 test` — all unit suites, the new one included.
- `make conformance`, `make js-conformance`, `make dom-conformance`, `make url-conformance` — unchanged.
- Node v22.22.3 cross-check where it has the names: `Event`, `EventTarget`, `MessageEvent` and `CustomEvent` are functions on both the main thread and `worker_threads`' globals. `ErrorEvent`, `CloseEvent` and `PromiseRejectionEvent` are browser classes with no Node counterpart; those are held to the page realm's own answers, which the worker must match segment for segment.
