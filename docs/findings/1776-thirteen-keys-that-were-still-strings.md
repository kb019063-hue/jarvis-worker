# Finding 1776: thirteen keys that were still strings

Phase 1726 gave `Symbol.iterator` a key no script string can be and mended the
two directions of the collision for it. The other thirteen well-known symbols
kept the string their names spell, and both directions were open for each of
them:

```
var o = {'@@species': 1};
Object.keys(o)        Node v22.22.3: ['@@species']      before: []
JSON.stringify(o)     Node v22.22.3: {"@@species":1}    before: {}
for (k in o) {}       Node v22.22.3: one turn           before: none

var t = {'@@toStringTag': 'X'};
Object.prototype.toString.call(t)   Node: [object Object]   before: [object X]
var p = {'@@toPrimitive': () => 42};
+p                                  Node: NaN              before: 42
```

## Why it happened

The property table is keyed by strings, and a symbol's key *was* one:
`"@@species"` for `Symbol.species`, `"@@toStringTag"` for `Symbol.toStringTag`,
and eleven more, written literally at 94 sites in 31 files. Since Phase 1726
the key filters ask the registry rather than the first two bytes, so a key that
matched a registered symbol was hidden — and a key that matched a registered
symbol was also *read* as that symbol, which is how a script's own
`@@toStringTag` string became a tag and its `@@toPrimitive` string a hook.

Two answers, one cause: the engine could not tell a script's `"@@species"`
from `Symbol.species`, because they were the same string.

## The fix

One byte, as the iterator's: `"@@\x01species"` and its twelve siblings, in the
constants of `JsBuiltins.hpp` and in every literal that spelled them. The
registry keeps the mapping back to the symbol and its description, so
`Object.getOwnPropertySymbols`, `String(Symbol.toStringTag)` = `Symbol
(Symbol.toStringTag)` and the proxy messages read as before, and every tag,
hook and `instanceof` that reads the symbol reads the same property it did.

`Symbol.for`'s keys (`@@for:`, `@@sym:`) are the registry's own and are not
symbols a script names, which is why they keep their spelling.

## One expectation was the bug

`tests/suites/366-async-and-generator-function-prototypes.cpp` asked
`%AsyncFunction.prototype%`'s descriptor through `'@@toStringTag'` and
asserted `false/false/true` — an answer only the collision could give. It asks
`Symbol.toStringTag` now, and asserts that the string answers `undefined`,
which is Node's answer and what this engine answers since the byte.

## What it means

A symbol's key must be a key no string can be. That is now true of all fifteen
of the engine's well-known symbols; a scan of `src/` and `include/` finds no
`"@@"`-prefixed key left that a script could spell, but for `Symbol.for`'s own
two forms.
