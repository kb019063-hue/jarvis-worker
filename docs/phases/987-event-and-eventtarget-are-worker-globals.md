# Phase 987 — Event and EventTarget are worker globals

- **Finding:** [987 — A worker realm had no Event or EventTarget binding to name](../findings/987-a-worker-realm-had-no-event-or-eventtarget-binding.md)
- **Task:** [WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md) (row 46)
- **Suite:** `tests/suites/987-event-and-eventtarget-are-worker-globals.cpp`
- **Pull request:** `#987`
- **Date:** 2026-12-10

## What changed

### 1. The no-document install (`src/js/JsInterpreter.cpp`)

A realm with no window — a worker, a script run on its own — builds its global scope in `JsInterpreter`'s setup, where the `if (!m_document)` block has defined by name the interfaces a script needs since fetch and the codecs. The base event pair was not among them. `Event` and `EventTarget` existed only as page globals — members the Window setup hands to `attach_window` — so in a worker `typeof Event` was `"undefined"`, and although `WebSocket.prototype` already reached the realm's own `EventTarget.prototype` object (Phase 756), the name `EventTarget` resolved to nothing: `ws instanceof EventTarget` and `new Event('ping')` both threw `ReferenceError` in a worker.

The block now defines `Event` and `EventTarget` as `dom_realm.ctor(name)` — the realm's own interface object, built by the same per-realm machinery Phase 173 used for `Request`/`Headers`/`Response`.

### 2. The `self` mirror (`src/js/Worker.cpp`)

The worker's `self` object mirrors the scope's engine globals by hand (`fetch`, `Request`, `Worker`, `WebSocket`, `OffscreenCanvas`, `Path2D`, `ImageData`); `Event` and `EventTarget` join the mirror the same way, so `self.Event === Event` and `self.EventTarget === EventTarget` hold. The reference's `self` is the WorkerGlobalScope itself, so "the scope's names are also on `self`" is the engine's own shape for that.

### 3. Relationship to Phase 997

Phase 997 (PR `#997`) landed a superset of this work: it defines the full event family (`Event`, `EventTarget`, `CustomEvent`, `MessageEvent`, `ErrorEvent`, `CloseEvent`, `PromiseRejectionEvent`) in the same two locations. When `#997` merged into `main`, the conflicts in `src/js/JsInterpreter.cpp` and `src/js/Worker.cpp` were resolved by taking `#997`'s version, so this branch's source files carry no change beyond what `#997` already put on `main`. What `#987` adds is the focused regression suite below.

## Oracle

`tests/suites/987-event-and-eventtarget-are-worker-globals.cpp` holds the engine to the page as the control: three parts — a no-window realm (`JsInterpreter` with no document), a window realm, and real classic and module workers via `data:` URLs. Each part checks that `typeof Event` and `typeof EventTarget` are `"function"`, that `new Event('ping')` answers with the right `type`, that a plain `EventTarget` answers `addEventListener`/`dispatchEvent` with target/currentTarget identity, that `WebSocket`'s prototype chain reaches `EventTarget.prototype`, and that `new WebSocket(...)` answers `instanceof EventTarget`. The worker's `self` mirror is checked for `self.Event` and `self.EventTarget`. On the pre-phase engine, every worker-realm check fails with `ReferenceError`.

## Verification

- `make -j2 build/litebird` — build complete.
- `make -j2 suite SUITE=tests/suites/987-event-and-eventtarget-are-worker-globals.cpp` — passes alone.
- Regression: `tests/suites/756-websocket-has-an-interface-prototype.cpp` passes.
- CI: all 11 non-skipped jobs green on the merge head.
