# Finding 1306 — the legacy `RegExp` statics answered for any receiver

B.2.5.2's step — *let R be the this value; if `SameValue(R, %RegExp%)` is
false, throw a `TypeError`* — was not asked at all. The twenty legacy
accessors of `install_regexp_builtins` (`src/js/BuiltinsRegExp.cpp`) were
unbranded: their getters and setters read and wrote the realm's statics for
whatever receiver the call carried. Measured on the row's first hour, with
the runner's `$262` of Phase 1254 in place and the focused directory run whole
(`annexB/built-ins/RegExp/legacy-accessors`, 24 files): 1 of 24 passed, and
the eighteen receiver tests failed — not only the six cross-realm ones the
row of task 1254 was written from, but `this-not-regexp-constructor.js` and
`this-subclass-constructor.js` with them, so the task file's "sibling half is
already right" no longer held by the time the row was taken. In the engine, a
plain object, a primitive (whose sloppy default this is the global object), a
bare call, a `RegExp` instance, `RegExp.prototype`, a subclass of the
constructor and another realm's `RegExp` constructor all read the last match
and wrote `input`; test262 asks a `TypeError` from every one of them, for
getter and setter alike.

The browsers are not the law here, and this was measured before it was
decided: Chromium 158.0.0 answers the stored string for every receiver in the
list (`tools/watch/chrome.sh`, 21 December 2026), and Node v22.22.3 with it —
both keep the accessors unbranded. The standard's `esid: pending` files ask
the throws, and the row took the standard's side on purpose; the deliberate
disagreement that remains is the other one, the prop-desc files' inert
setters, which test262 wants absent and Node keeps, and which stays Node's
side out of this row (suite 1077 follows Node there, and its `unbranded` and
`no-argument` lines — the two that read the string through an unbranded
receiver — are the two that read the throws now).

Phase 1306 asks the step in one place: a `checked` wrapper around every
accessor, getter and setter alike, that compares the receiver with the
constructor the accessor sits on and throws before the reader or writer is
reached. The comparison is `SameValue` against a native function, which is an
identity test, and the identity the engine answers it with is the payload
address — a copy of the constructor shares it, nothing else in any realm has
it, and the wrapper needs to keep no `JsValue`, no cell and no handle to hold
it.

That last point is the part of this finding that is not about `RegExp`. The
first implementation captured the constructor as a `JsValue` inside the
wrapper's `std::function`, and suite 1008 — a GC suite a realm's worth of
pages away — failed with a delta of 103 cells. The collector counts the
references it can see stored inside cells; what a `std::function` captures is
invisible to it, so a cell pointed at only from inside a capture reads as
held from outside and is a root for ever: the captured constructor kept its
whole realm's `RegExp` web alive — the accessors that hang off it, and the
intrinsic cells those reach — after the page that owned the realm was
destroyed. `Extra::captured`, the channel `Function.prototype.bind` uses for
exactly this, rooted the same island in this shape. The wrapper takes the
payload's address instead — an address is no handle, it retains nothing, and
the collector's counting is exactly what it was before. The law the engine
already wrote down (Heap.hpp: the collector cannot look inside C++ locals,
`std::function` captures or the containers native code keeps values in) now
has its RegExp example.

Numbers, before and after the phase: the focused directory 1/24 → 19/24, the
eighteen receiver tests gained and none lost; the five prop-desc failures
unchanged; the whole `annexB/built-ins/RegExp` tree 37 → 55 of 62; the full
runner's directories unchanged (the legacy-accessors directory is not among
the runner's defaults); suite 1008's GC delta 103 → 0; the engine's 1,151
suites green.
