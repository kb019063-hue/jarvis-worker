# The other well-known symbols are still keyed by the names they spell

Phase 1726 gave `Symbol.iterator` and `Symbol.asyncIterator` a key no script
string can be (`"@@\x01iterator"`, `"@@\x01asyncIterator"`), removed the nine
literal `"Symbol.iterator"` / `"@@iterator"` aliases the engine kept beside
them, and made the two key filters ask the symbol registry rather than the
first two bytes of a key.

The other well-known symbols are unchanged: `@@species`, `@@toStringTag`,
`@@toPrimitive`, `@@hasInstance`, `@@match`, `@@matchAll`, `@@replace`,
`@@search`, `@@split`, `@@unscopables`, `@@dispose`, `@@asyncDispose`,
`@@isConcatSpreadable` (the `kSymbol*Key` constants of
`include/litebird/js/JsBuiltins.hpp`) and the keys `js_symbol_for_key` makes
at run time (`"@@for:"` and `"@@sym:"`). Their keys are still the strings a
script spells, so a script's own string key of one of those names is read as
the symbol's key for a lookup and, since Phase 1726, hidden from every
enumeration because a symbol of that name is in the registry:

```
var o = {'@@species': 1};
Object.keys(o)        Node v22.22.3: ['@@species']      here: []
JSON.stringify(o)     Node v22.22.3: {"@@species":1}    here: {}
```

Nothing in the corpora measures it: test262, WPT, `js-conformance` and the
suite of Phase 1726 all pass with it as it is, which is why Phase 1726 left
it alone rather than grow a diff over the bindings.

**Still open:** the one byte, applied to `JsBuiltins.hpp`'s constants and to
the literals that spell them in the bindings — where each of those keys is
also defined for a DOM interface (`DomBindings`, `DomCollectionBindings`,
`DomEventBindings`, `DomFormBindings`, `TypedArray`, `Streams`) — and the
`"@@for:"` / `"@@sym:"` forms, which are the registry's own and reach no
script. Then the five checks above (and their mirror for `@@toStringTag`, a
key `Object.prototype.toString` asks on every call) are Node's answers.

## Files

`include/litebird/js/JsBuiltins.hpp` (the thirteen `kSymbol*Key` constants),
`src/js/JsOps.cpp` (`js_symbol_for_key`, `js_new_symbol`, `js_is_symbol_key`),
and every file that spells one of those keys as a literal.

## Described in

Phase 1726 and finding 1726 (`docs/phases/1726-an-iterators-symbol-key-is-a-key-of-its-own.md`,
`docs/findings/1726-the-iterator-key-was-the-string-that-spells-it.md`), which
made the same change for the iterator's two keys.
