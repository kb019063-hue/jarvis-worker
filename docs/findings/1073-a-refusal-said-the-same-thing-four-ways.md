# Finding 1073 — a refused write said the same thing whatever refused it

## What was wrong

`[[Set]]` answers false in five different ways, and ECMA-262 gives each a
different consequence: a data property whose `[[Writable]]` is false, an
accessor with no setter, an object that is not extensible, an array whose
`length` may not move, and an exotic object that refuses on its own. Chrome
and Node word all five differently, because a page's error log is where a
reader learns which one happened.

This engine had one sentence for four of the five, and it was not any
engine's sentence:

    Cannot assign to read only property 'x' of object

Node v22.22.3 says, for the same four writes:

    Cannot assign to read only property 'x' of object '#<Object>'   (read-only data)
    Cannot set property x of #<Object> which has only a getter      (getter-only)
    Cannot add property y, object is not extensible                 (not extensible)
    Cannot assign to read only property 'length' of … '[object Array]'  (read-only length)

and a strict assignment said a fifth thing no engine says at all —
`Cannot set property 'x' of this object` — for every one of them.

The object half was missing from the read-only sentence (the `'#<Object>'`
slot), and every object was named the same way, which is the other half of
the defect: V8's `Object::NoSideEffectsToString` names a receiver `#<Ctor>`
when its `toString` is still the builtin and its `constructor` is a named
function, and `[object Tag]` otherwise — so a `Map` is `#<Map>`, an array is
`[object Array]`, a `Date` is `[object Date]`, a class instance is `#<C>`,
and a receiver with no prototype is `[object Object]`.

A read-only property names the *holder* of the descriptor, not the receiver:
a getter on `A.prototype` says `#<A>` even when the object written to is a
`B`. That is visible in `super.x = v`, which names the holder too.

The defect was found by differential probing against Node v22.22.3, not by a
task row: no row named it. `docs/findings/` records it because a suite that
pinned the invented string existed (`425-global-var-fast-path.cpp`) and had
to be mended with it.

## What changed

`JsValue::set_refusal_text` reads the reason off the chain *after* the
refusal, the way V8's `Object::SetProperty` reads it off its
`LookupIterator` — own descriptor first, then the first prototype that has
one — and `set_failure_message` builds V8's sentence for it. Nothing runs: a
getter is never called and a proxy never asked, so naming a cause cannot
have effects the failed write did not have. `set_property`'s callers
(`Object.assign`, `PutValue`, the with-scope and global paths, `super`,
`Array.prototype.push`, and the array helpers `set_place_or_throw` and
`set_length_or_throw`) now ask for the sentence instead of writing one out.

`push` asks extensibility before `length` for a frozen array, as V8 does:
`Object.freeze([1]).push(2)` says "Cannot add property 1, object is not
extensible", not anything about `length`.

Two things are deliberately not matched: a typed array's refusal, and the
`@@toStringTag` of a typed array or an iterator, because this engine has
neither — a separate gap. An error's `toString` is reproduced for the
common case (`TypeError: boom`), read from the builtin prototype the error
inherits rather than by running anything.

## Evidence

Every string is Node v22.22.3's, measured on the same source; the matrix is
in the phase file and the suites pin it.
