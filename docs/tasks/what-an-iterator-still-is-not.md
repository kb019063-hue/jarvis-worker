# What an iterator still is not

**What an iterator still is not**: a symbol is a string in this engine, so a property key cannot be one. `Symbol.iterator` is the key `"@@iterator"`, and `"@@iterator" in []` is `true` where the case of `iteration.dat` asks for `false`; `BuiltinsArray.cpp` registers the array's iterator under `"Symbol.iterator"` as well, for the same reason. Phase 92 gave each kind a prototype between it and `%IteratorPrototype%`, with the kind's one `next` and a `Symbol.toStringTag`, so `Object.getPrototypeOf(it).next` is a function a script can replace and `Object.prototype.toString.call(it)` names the kind; the loop fast paths now ask whether that `next` is still the installed one (`holds_installed_next`) before reading elements directly, and take the long way when it is not. Phase 531 ([phase](docs/phases/531-iterator-constructor-from-and-helpers.md), [finding](docs/findings/531-iterator-prototype-lacked-es2025-helpers-and-constructor.md)) adds the abstract `Iterator` constructor, `Iterator.from`, `%WrapForValidIteratorPrototype%`, `%IteratorHelperPrototype%`, `%IteratorPrototype%` accessors (`constructor`, `@@toStringTag`), and all 11 helpers/consumers (`map`, `filter`, `take`, `drop`, `flatMap`, `toArray`, `forEach`, `some`, `every`, `find`, `reduce`), taking `built-ins/Iterator` from 15/684 to **315/684** (297/412 ES2025 targets; `*IteratorPrototype` 72/73), and fixes `iteration_result()` own data properties in `BuiltinsArray.cpp`. Phase 560 ([phase](docs/phases/560-generator-prototype-and-generator-function.md), [finding](docs/findings/560-generator-prototype-lacked-methods-and-chain.md)) adds GC-rooted `%GeneratorPrototype%` inheriting `%IteratorPrototype%` (`next`, `return`, `throw`, `constructor`, `@@toStringTag`), per-generator-function `.prototype`, spec descriptors and constructor on `GeneratorFunction` / `%GeneratorFunction.prototype%` (with `super()` returning callable `Function` / `GeneratorFunction` subclass functions), and `try..finally` return propagation (`built-ins/GeneratorPrototype` **61/61**, `built-ins/GeneratorFunction` **21/23**, `built-ins/Iterator` **417/684**). Phase 573 ([phase](docs/phases/573-async-generator-prototype-and-queue.md), [finding](docs/findings/573-async-generator-prototype-lacked-chain-and-queue.md)) adds GC-rooted `%AsyncIteratorPrototype%` (`[Symbol.asyncIterator]`) and `%AsyncGeneratorPrototype%` (`next`, `return`, `throw`, `constructor`, `@@toStringTag`), per-async-generator `.prototype`, `AsyncGeneratorFunction` / `AsyncFunction` compilation and descriptors, and the non-blocking ECMA-262 async generator FIFO request queue and suspension/resumption protocol (`built-ins/AsyncGeneratorPrototype` **48/48**, `built-ins/AsyncGeneratorFunction` **21/23**, `built-ins/AsyncFunction` **17/18**, `language/{expressions,statements}/async-generator` **923/924**, `verify_async_generator.py` **7/7**). Phase 564 ([phase](docs/phases/564-iterator-roots-are-not-external.md), [finding](docs/findings/564-the-traced-root-had-an-opaque-twin.md)) stores `js_make_iterator` roots once in collector-visible state and passes that store into opaque steps; discarded iterators now leave flat one-collection residue while live roots survive GC.

**Phase 606** ([phase](docs/phases/606-typed-array-iterators.md), [finding](docs/findings/606-typed-array-iterators.md)) gives typed-array iterators the shared `%ArrayIteratorPrototype%`, inherited `next` and iterator helpers; borrowed array iterator methods also use the typed view's internal length and bounds.

**Phase 618** ([phase](docs/phases/618-iterator-next-brands.md), [finding](docs/findings/618-iterator-next-brands.md)) gives Map, Set, String, RegExp String and the shared Web IDL iterator `next` distinct internal brands, preserving cross-realm borrowing. **Phase 630** ([phase](docs/phases/630-web-idl-iterator-brands.md), [finding](docs/findings/630-web-idl-iterator-brands.md)) separates the URLSearchParams and FormData iterator prototypes and brands. **Phase 665** ([phase](../phases/665-regexp-string-iterator-return.md), [finding](../findings/665-regexp-iterator-return-is-not-required.md)) audits the previously listed `return` on RegExp String Iterator: no built-in `return` is required; the standard and Node specify/observe its absence. IteratorClose still invokes a user-supplied method. What remains open is the symbol-key representation above.

## Files

`src/js/JsValue.hpp` (`PropertyMap`, the part that would become a key), `src/js/JsValue.cpp`, `include/litebird/js/JsBuiltins.hpp`, `src/js/BuiltinsIterator.cpp`, `src/js/BuiltinsArray.cpp`, `src/js/BuiltinsCollections.cpp`, `src/js/BuiltinsRegExp.cpp`, `src/js/BuiltinsString.cpp`, `src/js/JsOps.cpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `include/litebird/js/JsInterpreter.hpp`, `include/litebird/js/Generator.hpp`, `src/js/TypedArray.cpp`, `src/js/DomFormBindings.cpp`, `src/js/DomUrlBindings.cpp`

## Described in

Phase 63, section 6; Phase 92, finding 98; Phase 531, finding 531; Phase 560, finding 560; Phase 564, finding 564; Phase 573, finding 573; one failing case of `iteration.dat` (`no property is named 'Symbol.iterator' or '@@iterator'`)

## Note

The one thing not to undo: `next` belongs to the prototype, and the fast path's permission to skip it is a question asked of the prototype, not an assumption made about the iterator

## Phase 1726

**Done** ([phase](../phases/1726-an-iterators-symbol-key-is-a-key-of-its-own.md), [finding](../findings/1726-the-iterator-key-was-the-string-that-spells-it.md)): a symbol's property key is no longer the string that spells it. `kIteratorKey` is
"@@\x01iterator" and `kAsyncIteratorKey` "@@\x01asyncIterator", the nine literal
"Symbol.iterator" / "@@iterator" aliases are gone from the built-ins, the `arguments`
object copies the symbol's key only, and the two key filters ask the symbol registry
(`js_is_symbol_key`) instead of a key's first two bytes. `'@@iterator' in []` is false,
`[]['@@iterator']` is undefined, a script's own `@@anything` property enumerates again,
`iteration.dat` is 1,203/1,203 and test262 is unchanged at 15,669 of 15,686.

**Still open:** the other well-known symbols (`@@species`, `@@toStringTag` and the eleven
beside them) are keyed exactly as their names still, so a script's own string key of one
of those names is hidden from `Object.keys` — the same one byte, across `JsBuiltins.hpp`
and the bindings, [a row of its own](1726-the-other-well-known-symbol-keys-still-spell-their-names.md).
The row's strike in `AGENTS.md` is in this pull request beside it.
