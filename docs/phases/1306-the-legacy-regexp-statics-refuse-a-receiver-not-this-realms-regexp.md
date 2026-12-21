# The legacy `RegExp` statics refuse a receiver that is not this realm's `RegExp`

**Phase 1306** closes row 157 (task 1254): B.2.5.2's receiver rule — *let R be
the this value; if `SameValue(R, %RegExp%)` is false, throw a `TypeError`* —
is asked now by every one of the twenty legacy accessors (`input`, `$_`,
`lastMatch`, `$&`, `lastParen`, `$+`, `leftContext`, `` $` ``, `rightContext`,
`$'`, `$1`–`$9`), getter and setter alike, through one wrapper (`checked` in
`install_regexp_builtins`, `src/js/BuiltinsRegExp.cpp`) that sits between the
accessor and its reader and throws before either is reached. Before the
wrapper the accessors were unbranded the way the browsers are: any receiver at
all was accepted — a plain object, a primitive (whose sloppy default this is
the global object), a bare call, a `RegExp` instance, `RegExp.prototype`, a
subclass of the constructor, and a `RegExp` built in another realm. The whole
receiver family of test262's `esid: pending` files failed, and it is wider
than the row was written from: not the six `this-cross-realm-constructor.js`
tests alone but eighteen, the three receiver tests of all six names —
`this-cross-realm-constructor.js`, `this-not-regexp-constructor.js` and
`this-subclass-constructor.js` alike — so
`annexB/built-ins/RegExp/legacy-accessors` went from 1 of 24 to 19 of 24. The
five that remain are the prop-desc files' inert-setter demand, which this row
does not take (below).

The brand is the constructor's own payload, and nothing more: the wrapper
holds the address of the payload the constructor's `JsValue` carries, and a
receiver passes only when its payload is that address — `SameValue` against a
native function is an identity test, and the payload is the identity a copy of
the function shares and nothing else does. Nothing is retained for it: no
`JsValue`, no cell, no handle. The first implementation kept the constructor
as a `JsValue` captured inside the wrapper's `std::function`, and the
collector's law caught it the same hour (finding 1306): suite 1008's GC-delta
assertion failed with 103 cells that a page's death could not reclaim, because
the collector cannot see inside a `std::function`'s captures and treats what
it cannot account for as a root — the dead realm's whole `RegExp` web lived
under those copies for ever. `Extra::captured`, the law
`Function.prototype.bind` follows, rooted it too in this shape; the payload
address roots nothing, and the wrapper keeps nothing else.

One deviation is deliberate, and it was measured before it was taken:
Chromium 158.0.0 (through `tools/watch/chrome.sh`, 21 December 2026) and Node
v22.22.3 answer the stored string for *every* receiver — the browsers keep
the accessors unbranded, and Node's property-desc answers go with that. The
standard and test262's `this-*` files ask the throws, and the row takes the
standard's side on purpose. One suite changed with the decision:
`tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp` read the stored
string through a plain object (`unbranded`) and through a bare call
(`no-argument`) because Node does, and reads the throws now; every other line
of it still answers as Node answers. The five prop-desc failures stay as they
were: test262 asks for the accessors' setters to be absent, Node keeps them,
and suite 1077 follows Node — that disagreement stays Node's side, out of
this row's scope.

`tests/suites/1306-a-cross-realm-regexp-is-not-this-realm-s-regexp.cpp` asks
the law in one realm and across an iframe realm, seventeen lines: the
constructor answers (`RegExp.lastMatch` and `d.get.call(RegExp)` alike), a
plain object, a primitive, a bare call, an instance, `RegExp.prototype` and a
subclass — read and write — throw; `Reflect.get(RegExp, '$1', RegExp)`
answers and `Reflect.get(RegExp, '$1', frame.RegExp)` throws; the frame's
accessors throw for this realm's constructor and this realm's for the frame's;
the statics stay realm state, the frame's match leaving this realm's slot
where it was; the branded setter stores, and a plain receiver throws without
storing.

## Files

`src/js/BuiltinsRegExp.cpp` — the wrapper and the twenty accessor
definitions that go through it;
`tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp` — the two
lines that followed Node into the throw;
`tests/suites/1306-a-cross-realm-regexp-is-not-this-realm-s-regexp.cpp` — new.

## Described in

[task 1254](../tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md)
(row 157 of AGENTS.md's table).
