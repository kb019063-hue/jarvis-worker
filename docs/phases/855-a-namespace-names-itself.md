# Phase 855 — a namespace object names itself

`built-ins/Reflect/Symbol.toStringTag.js` failed while its siblings for `Math`
and `JSON` passed. The test is three lines of `propertyHelper.js`: a namespace
object carries an own `Symbol.toStringTag` with the value of its own name, and
the attributes a namespace's name has — not writable, not enumerable,
**configurable**. §28.1.14 gives `Reflect` exactly what §21.3.3 gives `Math` and
§25.6.4 gives `JSON`, and the engine had done the second two:

```
                      before                    after
Math[@@toStringTag]   "Math"   (c:true)         "Math"
JSON[@@toStringTag]   "JSON"   (c:true)         "JSON"
Reflect[@@toStringTag]  absent                  "Reflect" (c:true)
Object.prototype.toString.call(Reflect)
                        "[object Object]"       "[object Reflect]"
```

§20.1.3.6 asks a value for its own `@@toStringTag` **before** its built-in
brand, which is why the absence of the tag was visible as a wrong answer rather
than as a missing one: `Reflect` reported itself as an ordinary object, which is
the one answer it must never give.

## Why the siblings passed

Because `Math` and `JSON` had the property and `Reflect` had not been given it.
This is not a rule the engine gets wrong; it is a rule applied twice out of the
three namespace objects the standard has that the engine implements. `Atomics`,
`Intl` and `WebAssembly` are not in this engine at all, so `Reflect` was the
whole of the gap, and the fix is one line beside the `Math` and `JSON` ones:

```cpp
reflect.define_property("@@toStringTag", JsValue::make_string("Reflect"), PropertyMap::Configurable);
```

`PropertyMap::Configurable` alone is the right descriptor on this engine: the
flag means "configurable, and neither writable nor enumerable", which is what
the observed descriptor shows and what a namespace's name has.

## What was measured

One test, and it is the one that named the fault:

```
default directories   15,444 -> 15,445    (fail 242 -> 241)
                      gained 1, lost 0
whole suite           37,958 -> 37,959    (fail 10,001 -> 10,000)
                      gained 1, lost 0
```

The whole-suite figures are this branch's own, from a two-binary run of the same
command against the same build with and without the change — `before` 37,958 and
`now` 37,959. They are **not** compared with the 37,923 the ledger carried: that
figure came from 4 December and is 35 behind this branch's baseline because of
phases that landed on `main` since, which a single-binary reading of today's
tree would have charged to this one-line change.

## What is not here

`Atomics`, `Intl` and `WebAssembly` do not exist in this engine, so their
namespaces have no tag to check.

Two `no-key.js` tests still fail and are **not** a `Symbol.keyFor` fault:
`keyFor` answers `undefined` for every well-known symbol it has, `Symbol.iterator`
included. They fail on `Symbol.asyncDispose` and `Symbol.dispose`, which are
absent here — deliberately deferred with `using`, which the engine does not
parse — so the call is made with `undefined` and `keyFor` refuses it. Building
those two symbols is that deferral's work, not this phase's.

The row for `Object-produced Symbol property keys` (Phase 538) lists two open
items; both are stale as of this phase. `Symbol.prototype[Symbol.toPrimitive]`
exists and is a function (Phase 570 gave it), and internal string-backed Symbol
keys are what Phase 538 itself fixed. Worth checking that row rather than
believing its note.
