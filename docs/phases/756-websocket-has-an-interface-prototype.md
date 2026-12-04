# Phase 756 — `WebSocket` has an interface prototype

**Finding:** [`docs/findings/756-websocket-had-no-interface-prototype.md`](../findings/756-websocket-had-no-interface-prototype.md)
**Task:** [`docs/tasks/websocket-binary-frames-permessage-deflate-typed-event.md`](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md),
the "`WebSocket.prototype` remains tracked in the host-constructor row" of its
**Still open** line

## What landed

| file | |
| :--- | :--- |
| `src/net/WebSocket.cpp` | `WebSocketExotic`, `require_socket_this`, the per-realm prototype (`make_ws_prototype`) and its registry; `attach_ws_js_instance` sets a prototype and nothing else; the three dispatchers call `dom::dispatch`; `JsOwnerState` keeps the instance and no listeners |
| `include/litebird/net/WebSocket.hpp` | the six methods that fed the socket's own listener list are gone (`set_onopen` … `remove_event_listener`) |
| `src/js/JsOps.cpp` | the comment of `js_ordinary_has_instance`: three host constructors are left without a `prototype`, not six |
| `tests/suites/756-websocket-has-an-interface-prototype.cpp` | one suite: 36 checks of the shape, then a socket against a loopback server |
| `tools/security/verify_websocket.py` | the page registers `onopen` and `onerror` before their two listeners, which is the order the DOM's dispatch needs; no expectation is changed |
| `docs/tasks/websocket-binary-frames-permessage-deflate-typed-event.md` | the **Still open** line, the files and the write-ups |

## What changed

`WebSocket` was a native function with no `prototype`, and a socket was an
object with eighteen own properties — six accessors, four constants, four
event-handler data properties and four native functions, each a closure over
that one socket. So `ws instanceof WebSocket` was `false`, two sockets had two
different `send` functions, there was nothing to patch, and the events ran on
a listener list the socket kept beside itself.

The members are now on `WebSocket.prototype`, which inherits from
`EventTarget.prototype`, and an instance has no own property at all. The
members find their socket through a `WebSocketExotic` on the instance and
throw a `TypeError` for any other receiver, which is Web IDL's brand check:
before, every member was a closure over its own socket, so
`ws.send.call({}, 'x')` sent on that socket. `addEventListener`, `removeEventListener` and `dispatchEvent` are
inherited; `onopen`, `onmessage`, `onerror` and `onclose` are accessors over
the DOM's event-handler store; and `open`, `message`, `error` and `close` are
dispatched by `dom::dispatch`, the same code that dispatches a click. The
constructor is `WebSocket` of `length` 1, its `prototype` is not writable and
not configurable, and the four constants are on it and on the prototype.

One thing changes for a page that used both: an event handler attribute is now
a listener like any other, in the order it was first set, where before it ran
before every listener of the socket. `ws.addEventListener('open', a);
ws.onopen = b` calls `a` and then `b`, as it does for an element and for an
`XMLHttpRequest` here, and as it does in a browser; `ws.onopen = b;
ws.addEventListener('open', a)` calls `b` and then `a`.
`tools/security/verify_websocket.py` registered its two listeners first and
expected `property,first`; its page now sets the handler attribute first, and
what it expects is unchanged.

The shape is Node's (v22.22.3, undici's `WebSocket`), property by property:
names and their order, `length`s, and the `writable` / `enumerable` /
`configurable` of every one.

Three details are worth knowing for the next host constructor. The prototype's
`constructor` must be copied from the constructor *after* the constructor is
finished — `set_payload_captured` replaces a function's payload when the
payload is shared, and a copy made before it is a different function. The
prototype is registered per realm by the realm's id rather than by the address
of its intrinsics: an address can be that of a realm that has ended. And the
seventeen functions and the constructor are made without heap cells, as the
DOM's interface methods are: the first version gave each one a cell, a realm
grew by 39 cells (624 against 585, a realm with no window) and by 38 (634
against 596, a page), and a full `make test` — which leaves the cells of every
realm its suites made standing — stopped in
`automatic_gc_reclaims_churn_without_calling_gc`. A realm is now 588 and 598
cells.

## How it was verified

The script that measured the engine before the change measures it after:

```
$ ./build/litebird --run-script /tmp/ws/before.js /tmp/ws/page.html
typeof WebSocket = function
name = WebSocket  length = 1
typeof WebSocket.prototype = object
WebSocket.prototype own names = constructor,close,send,readyState,bufferedAmount,url,extensions,protocol,onopen,onerror,onclose,onmessage,binaryType,CONNECTING,OPEN,CLOSING,CLOSED
ctor own names = length,name,prototype,CONNECTING,OPEN,CLOSING,CLOSED
instanceof WebSocket = true  instanceof EventTarget = true
instance own names =
url = ws://127.0.0.1:1/  readyState = 0  binaryType = blob
toString = [object WebSocket]
send own? false  same across instances? true
WebSocket.prototype.send = function
onopen = null  hasOwn onopen = false
constants on ctor: 0,1,2,3
```

Before it, the same script printed `name = ""`, `length = 0`,
`typeof WebSocket.prototype = undefined`, `instanceof WebSocket = false`,
eighteen instance own names, `[object Object]`, and `send own? true  same
across instances? false`.

```
$ make suite SUITE=websocket_has_an_interface_prototype_and_its_instances_have_none
one_suite: 1 suite(s) passed, each alone: websocket_has_an_interface_prototype_and_its_instances_have_none
```

The suite's first half is the shape against Node's: the names and their order,
every `length`, every attribute triple, the getter-only attributes, the
constants and the `prototype` that do not move, the brand check on an
operation, a getter, a setter and an event-handler accessor, and the
constructor's two `TypeError`s, and `new` in front of an operation or of an
accessor function — 36 checks, each named, and the suite prints the names of
the ones that fail. Its second half is a socket against a
loopback server: a listener and `onopen` in the order they were set, a
`{ once: true }` listener, a `{ handleEvent }` object, `onmessage` after both,
`target` / `currentTarget` / `eventPhase` / `isTrusted`, a `close` event with
`code` 1000 and `wasClean`, `WebSocket.prototype.send` patched and called
through the instance, and after the close `dispatchEvent(new Event('ping'))`
through the inherited method. The realm has no window, which is what a
worker's is.

Against the engine as it stood the same suite stops on its first assertion:

```
$ make suite SUITE=websocket_has_an_interface_prototype_and_its_instances_have_none   # on main's sources
Running test: websocket_has_an_interface_prototype_and_its_instances_have_none... websocket shape: FAILED: WebSocket.prototype is undefined, and an interface prototype object is what this suite is about
test_suite: ./tests/suites/756-websocket-has-an-interface-prototype.cpp:222: ...: Assertion `result == "36 ok"' failed.
```

`make security-websocket` passes, 66 checks and 0 failures; before the page
was put in the DOM's order it reported 11, all of them the sockets whose
handler attribute was set after two listeners (`ip_open_callback_order` was
`first`, where the check wants `property,first`, and the handlers that never
ran left the rest of their logs empty). The first CI run of this pull request
caught it: `make security-websocket` is a step of "Build & unit tests", and
the sandbox runs had not included it.

`make test` passes — all 781 engine test suites, the 780 of `main` and this
one — and nothing else moved: `make js-conformance` 1154/1158, `make
dom-conformance` 678/678, `make conformance` 1973/1973, `make
url-conformance` 1188/1188, `make wpt` 9570/9824 (254 fail as listed, 0 fail
and are not listed), `make reftests` 324 agree / 178 disagree with the ledger
at 178, `make diff-trees` 0 differ on each of its four runs; each was also run
on `main`'s sources in the same sandbox and printed the same numbers. The
three mutation fuzzers, run against `build/litebird` (the sandbox has no
sanitizer build), found nothing in 400 parser mutations, 700 pipeline runs (300 HTML
inputs through layout and render, 100 malformed or valid image cases) and 600
XML mutations. `make xml-conformance` and `make diff-xml` do not run here:
the first downloads the W3C suite, the second needs lxml.

## What is still open

- **`Worker`, `IntersectionObserver` and `ResizeObserver`** still have no
  interface prototype object: `Worker` is #750's, and the two observers are
  built in `src/js/JsInterpreter.cpp`, which #750 holds.
- **A realm with no window has no `Event` or `EventTarget` binding**, so
  `ws instanceof EventTarget` and `new Event('ping')` need the global a
  worker does not have. The prototype chain is right; the globals are in the
  files #750 holds, and the suite asks the realm for the constructor.
- **The `error` event keeps its `message` expando**, which is not in the
  specification and was there before this phase.
