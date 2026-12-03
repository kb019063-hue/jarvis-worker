# Finding 668 — The brand was asked second, and a primitive never got asked

**Severity:** every primitive that inherited a `Symbol.toStringTag` from its
prototype was branded by its own type instead, and a Symbol lost its brand
altogether — the tag on `Symbol.prototype` was unreachable, so a script could
delete it and change nothing, where ECMA-262 says the tag *is* the brand. A
`Map`, a `Set` and a `Promise` had the mirror-image problem: they answered
their class whether or not their tag stood, where the specification names them
by the tag and by nothing else.

§20.1.3.6 is a short algorithm and the order of its two questions is the whole
of it:

> 1. If Type(O) is Undefined, return "[object Undefined]".
> 2. If Type(O) is Null, return "[object Null]".
> …
> 15. Let tag be ? Get(O, @@toStringTag).
> 16. If Type(tag) is not String, set tag to builtinTag.
> 17. Return the string-concatenation of "[object ", tag, and "]".

There is no `[[SymbolTag]]` in that list. The built-in tags of step 15 are for
an Array, an Error, an Arguments object, a Date, a RegExp and the three
wrapper objects and for nothing else.

The engine asked in the other order, and for the wrong receivers:

    switch (value.type) {
        case JsType::Boolean: return "Boolean";
        case JsType::Number:  return "Number";
        case JsType::String:  return "String";
        case JsType::Symbol:  return "Symbol";
    }
    if (value.is_object_like()) { …read the tag… }

`value.is_object_like()` is false for every primitive, so a primitive's tag was
never read — not its own, which it cannot have, but not the one on the
prototype it inherits from either, which is exactly where §20.5.1.2 puts the
Symbol's. `Boolean.prototype[Symbol.toStringTag] = 'test262'` left
`toString.call(true)` answering `[object Boolean]` where Node answers
`[object test262]`, the same for Number and String, and
`delete Symbol.prototype[Symbol.toStringTag]` left `toString.call(Symbol())`
answering `[object Symbol]` where Node answers `[object Object]`.

The class switch had six cases §20.1.3.6 does not have: Map, Set, WeakMap,
WeakSet, Promise and Generator. Each is named by its own `@@toStringTag` in its
own section, so with the tag deleted (`delete Map.prototype[Symbol.toStringTag]`)
all six answered a brand they no longer had.

One function was the whole of it: `object_tag` reads the tag, and only
`Object.prototype.toString` calls it. There was nothing to thread through, and
no answer to keep in step — which is why the fix is the order of two questions
in twenty lines and the measurements moved by eight test262 tests and not by
one.

Verified on Node v22.22.3, 25 checks alike on both engines; **+8 test262 tests**
in the two directories that hold the tag's cases and **+8 across the whole
suite**, none lost. Three neighbouring shapes — the collection tags as data
properties, the typed-array tag, and the tags §20.1.3.6 does list — were
measured, found to agree with Node, and left alone.
