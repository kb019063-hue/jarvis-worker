# Finding 756 — a `WebSocket` had no interface prototype, and every socket carried its own eighteen members

**Phase:** [`docs/phases/756-websocket-has-an-interface-prototype.md`](../phases/756-websocket-has-an-interface-prototype.md)
**Task:** [`docs/tasks/websocket-binary-frames-permessage-deflate-typed-event.md`](../tasks/websocket-binary-frames-permessage-deflate-typed-event.md),
the "`WebSocket.prototype` remains tracked in the host-constructor row" of its
**Still open** line
**Found by:** reading `src/net/WebSocket.cpp` after Phase 173 gave `Headers`,
`Response` and `Request` an interface prototype object
([`docs/phases/173-fetch-request-constructor.md`](../phases/173-fetch-request-constructor.md)),
whose open list named `WebSocket` as one of the four host constructors without
one; measured with a script against `build/litebird`, and against Node
v22.22.3

## What was wrong

The WebSockets IDL is `interface WebSocket : EventTarget`. What the engine
installed was a native function with no `prototype` at all, and an instance
that carried every member of the interface as an own property:

```
$ ./build/litebird --run-script /tmp/ws/before.js /tmp/ws/page.html
typeof WebSocket = function
name = ""  length = 0
typeof WebSocket.prototype = undefined
ctor own names = CONNECTING,OPEN,CLOSING,CLOSED
instanceof WebSocket = false  instanceof EventTarget = false
instance own names = url,readyState,protocol,extensions,bufferedAmount,binaryType,CONNECTING,OPEN,CLOSING,CLOSED,onopen,onmessage,onerror,onclose,send,close,addEventListener,removeEventListener
url = ws://127.0.0.1:1/  readyState = 0  binaryType = blob
toString = [object Object]
send own? true  same across instances? false
WebSocket.prototype.send = undefined
onopen = null  hasOwn onopen = true
constants on ctor: 0,1,2,3
```

Six things follow from that, and every one of them is observable from a page:

- **`ws instanceof WebSocket` was `false`.** `js_ordinary_has_instance` reads
  `prototype`, finds none, and — because `WebSocket` is one of the six host
  constructors it was written to excuse
  ([`docs/phases/114-instanceof-asks-symbol-hasinstance.md`](../phases/114-instanceof-asks-symbol-hasinstance.md)) —
  answers `false` instead of throwing. `ws instanceof EventTarget` was `false`
  for the same reason: an instance's [[Prototype]] was `Object.prototype`.
- **Nothing could be patched or polyfilled.** `WebSocket.prototype.send` was
  `undefined`; the only `send` was the instance's own, and two sockets had two
  different `send` functions, each a closure over its own `shared_ptr`.
- **`Object.prototype.toString.call(ws)` was `[object Object]`**, where every
  engine answers `[object WebSocket]` (the `@@toStringTag` of the interface
  prototype object).
- **A socket was not an `EventTarget`.** It had `addEventListener` and
  `removeEventListener` of its own and no `dispatchEvent` at all; the two
  understood `type`, `callback` and `{ once: true }` and nothing else — no
  `capture`, no `passive`, no `signal`.
- **The listeners were not the DOM's.** `JsOwnerState` kept a list of its own
  beside the socket (`add_listener`, `remove_listener`,
  `snapshot_and_consume_once`), and each of the four events read
  `target.get_property("onopen")` and called it before that list. The order,
  the flags, the removal of a listener during a dispatch, the reporting of an
  exception a listener throws — all of it was a second implementation of what
  `dom::dispatch` does for every other target.
- **The event-handler attributes were data properties.** `ws.onopen = 5` read
  back `5`, where an event handler is `null` unless the value is callable.

The constants were on the constructor (as Web IDL wants) and on the instance
as well (as it does not); the constructor's `name` was `""` and its `length`
`0`, where the IDL's constructor takes one required argument.

## What changed

`src/net/WebSocket.cpp`, `include/litebird/net/WebSocket.hpp`, a comment in
`src/js/JsOps.cpp`, and the page `tools/security/verify_websocket.py` builds.

**The interface prototype object.** `WebSocket.prototype` is built once per
realm by `create_constructor`, and its [[Prototype]] is the realm's
`EventTarget.prototype` (`Realm::proto("EventTarget")`). Its own properties
are the IDL's, in the IDL's order — `constructor`, `close`, `send`,
`readyState`, `bufferedAmount`, `url`, `extensions`, `protocol`, `onopen`,
`onerror`, `onclose`, `onmessage`, `binaryType`, `CONNECTING`, `OPEN`,
`CLOSING`, `CLOSED` — and `@@toStringTag` `"WebSocket"`. The attributes are
the ones Web IDL gives them: operations `{ writable, enumerable, configurable }`,
accessors `{ enumerable, configurable }`, constants `{ enumerable }` only,
`constructor` `{ writable, configurable }`, the constructor's `prototype`
`{ }`, and the four constants on the constructor as well. The constructor is
`WebSocket` of `length` 1, and says `Class constructor WebSocket cannot be
invoked without 'new'` when it is called.

**The brand check.** Every member takes its receiver through
`require_socket_this`, which reads the socket from the instance's
`WebSocketExotic` and throws a `TypeError` for anything else —
`WebSocket.prototype.send.call({}, 'x')`,
`Object.getOwnPropertyDescriptor(WebSocket.prototype, 'url').get.call({})`,
`WebSocket.prototype.close.call(null)`. The accessors are named `get url` and
`set binaryType` as Web IDL names them, and every member carries the payload's
non-constructor mark, so `new` in front of an operation or of an accessor
function is a `TypeError`.

**The instance.** `attach_ws_js_instance` allocates one object, sets its
[[Prototype]] to the realm's `WebSocket.prototype`, and puts the socket in a
`WebSocketExotic`. It has no own property, so `Object.getOwnPropertyNames(ws)`
is empty, `ws.send === WebSocket.prototype.send`, and
`ws instanceof WebSocket` and `ws instanceof EventTarget` are both `true`.

**The events.** `dispatch_open_on_owner`, `dispatch_message_on_owner` and
`dispatch_error_and_close_on_owner` now make the event and hand it to
`dom::dispatch` with `trusted = true`; nothing else. `onopen`, `onmessage`,
`onerror` and `onclose` are accessors over `dom::get_event_handler` and
`dom::set_event_handler`, so a handler is stored where every other
`EventTarget`'s is and is called in the order it was set. That order is a
change for a page that used both: the handler attribute was called before
every listener of the socket, and it is now a listener — `addEventListener`
first, then the attribute, or the other way round, as the DOM has it. `addEventListener`,
`removeEventListener` and `dispatchEvent` are inherited, with `capture`,
`once`, `passive` and `signal`. `JsOwnerState` lost its listener list, its
mutex and its `snapshot_and_consume_once`; the GC root it registers while the
connection is open holds the instance and nothing else, and the six
`WebSocketObject` methods that existed only to feed that list
(`set_onopen` … `remove_event_listener`) are gone from the header.

**The realm registry.** `create_js_instance` has to answer with the object the
realm's constructor holds, so the prototype is registered per realm. The key
is `dom::current_realm().id`, which is never given out twice; the Fetch
registry is keyed by the address of the realm's intrinsics, and an address can
be that of a realm that has ended. A realm that never installed the global
still gets a prototype, built on demand.

**What it costs a realm.** The prototype is one heap cell, and its seventeen
functions and the constructor are made the way the DOM's interface methods are:
natives with no cell of their own, whose few properties stay in the table a
native function keeps them in until something asks for a cell. That is not a
detail. The first version used `js_make_method` and `function_cell()`, which
give every function a cell, and a realm grew from 585 cells to 624 (a realm
with no window) and from 596 to 634 (a page) — measured with
`Heap::default_heap().stats().alive_cells` around the constructor. A full
`make test` leaves the cells of every realm its suites made standing, and
`automatic_gc_reclaims_churn_without_calling_gc` allocates three objects
40,000 times and requires the automatic collector to have brought the heap
back to `base_alive + 2 * 8192`: the threshold of the next collection is the
live heap itself, so a standing heap that grows past the loop's allocations
stops the collections and the suite fails. It did, 733 suites into the run;
the same command on `main`'s sources — a copy of the tree without this pull
request's files — passed in the same sandbox (766 suites). With the functions
cell-less and the constructor's properties in its table, a realm is 588 and
598 cells: three and two more than before.

**One thing the phase got wrong first.** The first build had
`WebSocket.prototype.constructor !== WebSocket`, with both functions named
`WebSocket`. `JsValue::set_payload_captured` goes through `mutable_extra`,
which replaces the function's payload when the payload is shared — and the
prototype's `constructor` was a copy made before the call. The constructor is
now finished (payload captured, `prototype` defined) before its value is
copied into the prototype; `set_payload_captured`'s own comment says as much
("Call only while building the function value, before it is copied"), and
Phase 173's `Response` is built in that order.

`js_ordinary_has_instance` needed no code: it reads `prototype`, finds an
object, and walks the chain. Its comment named six host constructors without
one; three are left (`Worker`, `IntersectionObserver`, `ResizeObserver`).

## How it was verified

The same script, after the change:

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

Node v22.22.3's `WebSocket` (undici) is the oracle for the shape, and the
suite holds the engine to it property by property: the names and their order
on the prototype and on the constructor, every `length`, every `writable` /
`enumerable` / `configurable` triple, the getter-only attributes against
`binaryType` and the four handlers, the constants that do not move, the
`prototype` that is not replaced and not deleted, the brand check on each kind
of member, and the two `TypeError`s of the constructor.

```
$ make suite SUITE=websocket_has_an_interface_prototype_and_its_instances_have_none
one_suite: 1 suite(s) passed, each alone: websocket_has_an_interface_prototype_and_its_instances_have_none
```

The suite's 36 checks are each named, and it prints the names of the ones that
fail. Its second half is a socket against a loopback server, which is where
the events are: a listener and the `onopen` handler in the order they were
set, a `{ once: true }` listener that runs once, a `{ handleEvent }` object,
the `onmessage` handler after both, `target`, `currentTarget`, `eventPhase`
and `isTrusted` on the way, a `close` event with `code` 1000 and `wasClean`,
`WebSocket.prototype.send` patched so that the instance calls the patch, and
after the close `dispatchEvent(new Event('ping'))` through the inherited
method. The realm is one with no window (`JsInterpreter(nullptr)`), which is
what a worker has; the page realm was checked with the script above.

Against the engine as it stood the same suite stops on its first assertion:

```
$ make suite SUITE=websocket_has_an_interface_prototype_and_its_instances_have_none   # on main's sources
Running test: websocket_has_an_interface_prototype_and_its_instances_have_none... websocket shape: FAILED: WebSocket.prototype is undefined, and an interface prototype object is what this suite is about
test_suite: ./tests/suites/756-websocket-has-an-interface-prototype.cpp:222: ...: Assertion `result == "36 ok"' failed.
```

The eight suites that were already there — the RFC 6455 handshake, the
handshake security checks, the upgrade's cookies, TLS origin and mixed
content, binary frames, `permessage-deflate`, CONNECT tunneling, proxy
routing — pass unchanged.

`make security-websocket` (`tools/security/verify_websocket.py`, 66 checks)
passes, and it is where the change of order showed: its page registered two
listeners and then the handler attribute, and expected the attribute to run
first. With the DOM's dispatch the first listener ran and
`stopImmediatePropagation` kept the attribute from running at all, so the
socket that sends on `open` never sent, and 11 checks failed: the five of
that socket (handshake and echo, the trusted `message`, `close` and `open`
events, the dispatch state after `open`) and the six of the fail-closed
sockets (untrusted CA, wrong SAN, expired certificate, plaintext peer, and
the trusted `error` event with its dispatch state). Its page now sets the handler attribute before the two listeners; no
expectation is changed, and all 66 pass. The first CI run of this pull request
caught it, the step being one of "Build & unit tests".

`make test` passes — all 780 engine test suites, the 779 of `main` and this
one — and nothing else moved: `make js-conformance` 1154/1158, `make
dom-conformance` 678/678, `make conformance` 1973/1973, `make
url-conformance` 1188/1188, `make wpt` 9570/9824 (254 fail as listed, 0 fail
and are not listed), `make reftests` 324 agree / 178 disagree with the ledger
at 178, `make diff-trees` 0 differ on each of its four runs. Each of those was
also run on `main`'s sources in the same sandbox and printed the same numbers.
`make xml-conformance` (it downloads the W3C suite), `make diff-xml` (lxml)
and `make fuzz` (the sanitizer build) do not run in the sandbox; the three
mutation fuzzers were run against `build/litebird` instead — 400 parser
mutations, 700 pipeline runs (300 HTML inputs through layout and render, 100
malformed or valid image cases), 600 XML mutations — and found nothing.

## What is still open

- **`Worker`, `IntersectionObserver` and `ResizeObserver` still have no
  interface prototype object.** `Worker`'s is #750's (`src/js/Worker.cpp`),
  and the two observers are built in `src/js/JsInterpreter.cpp`, which #750
  holds as well.
- **A realm with no window has no `Event` or `EventTarget` binding.** The
  prototype chain is right (`Object.getPrototypeOf(WebSocket.prototype)` is
  `EventTarget.prototype` in a worker too), but `ws instanceof EventTarget`
  needs the global, and `new Event('ping')` has nothing to call. The worker
  globals are `src/js/Worker.cpp` and `src/js/JsInterpreter.cpp`; the suite
  asks the realm for the constructor instead, and says so.
- **The `error` event keeps its `message` expando.** It is not in the
  specification (`ErrorEvent` is what carries a message), and it was there
  before this phase; it is left for the callers that read it.
- **A socket is still not in any tree.** Its events go through the DOM's
  dispatch, and the path is the target alone, which is what the DOM does for a
  target that is not a node.
