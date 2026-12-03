# Finding 675 — The brand was a tag on a prototype, not the slot it named

**Severity:** a typed array's brand was a *property*, on the wrong object, with
the wrong attributes. `Uint8Array.prototype[Symbol.toStringTag]` was the string
`"Uint8Array"`, writable and enumerable, and every view of that kind answered
from it — so the prototype itself, which is not a view, named itself as one;
`Object.create(Uint8Array.prototype)` named itself as one; a view's brand could
be written over with `v[Symbol.toStringTag] = 'x'`; and a subclass's view got
whatever its prototype said rather than its own `[[TypedArrayName]]`.

The specification puts the tag somewhere else entirely. §23.2.3.38 is one
accessor on `%TypedArray%.prototype`:

> `%TypedArray%.prototype[@@toStringTag]` — the initial value is an accessor
> property with attributes `{ [[Get]]: …, [[Set]]: undefined, [[Enumerable]]:
> false, [[Configurable]]: true }`. The get accessor performs
> TypedArrayName(this), or `undefined` if this does not have a
> `[[TypedArrayName]]` internal slot.

and §20.1.3.6 asks for that slot directly: for a typed array, `hasTag` is
`[[TypedArrayName]] is not undefined`, the `Get(O, @@toStringTag)` is skipped,
and `builtinTag` is TypedArrayName(O).

One string table answers both. `element_name` is what the accessor's getter
returns and what `object_tag` brands with, so the property and the slot cannot
drift; the slot is asked only after no tag answered, because a script that
replaces the accessor with a plain value names the view — Node does, and a
slot-first order takes that away from it.

Two mistakes were made and caught here, both by a measurement rather than by
reading:

- the getter's `name` had to become `get [Symbol.toStringTag]`, because
  test262's `built-in-function-object` compares the source text of every
  built-in getter, and `get @@toStringTag` lost that test;
- asking the slot before the tag ignored a plain value a script had installed
  on `%TypedArray%.prototype`, which Node honours.

**+12 test262 tests** in `built-ins/TypedArray` (697 → 709 of 1,453), the two
`Symbol.toStringTag` directories going 3/18 → 15/18 and 0/2 → 1/2, and nothing
lost in `built-ins/Object`, `built-ins/Function` or `language/statements/class`.
