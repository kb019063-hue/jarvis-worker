# `Object.prototype.toString` asks `Symbol.toStringTag` first, for every receiver, since Phase 668

**`Object.prototype.toString` asks `Symbol.toStringTag` first, for every receiver, since Phase 668** ([phase](docs/phases/668-tostringtag-is-asked-first.md), [finding](docs/findings/668-the-tag-that-was-asked-second.md)): §20.1.3.6 answers `null` and `undefined` by type and then reads `@@toStringTag` with an ordinary `[[Get]]` for *every* other receiver, using it when it is a String; the built-in brands are the fallback. The engine answered a primitive's own type before asking anything, so a tag on the prototype a primitive inherits from was never reached — `Boolean.prototype[Symbol.toStringTag] = 'test262'` left `toString.call(true)` saying `[object Boolean]` — and a Symbol is the sharpest case, because its brand *is* the tag on `Symbol.prototype` and there is no `[[SymbolTag]]` in that list, so deleting the tag changed nothing where Node v22.22.3 answers `[object Object]`. Six class cases went the other way: Map, Set, WeakMap, WeakSet, Promise and Generator are named by their own `@@toStringTag` and by nothing else, so the class switch answered a brand a script had deleted.

## Files

`src/js/BuiltinsObject.cpp` (`object_tag`, the one reader of the tag, whose one caller is `Object.prototype.toString`)

## Described in

ECMA-262 §20.1.3.6, §20.5.1.2, §24.1.3.6, §24.2.3.5, §25.6.5.4

## Note

Closed: 25 checks in `tests/suites/668-tostringtag-is-asked-first.cpp`, Node v22.22.3 alike on all 25; test262 `built-ins/Object/prototype/toString built-ins/Symbol` **100/139 → 108/139 (+8)** measured on one tree with the change stashed and then applied, and the whole suite **15,408 → 15,416/15,686**, none lost; `make test` **683/683** and **114/114**, js-conformance **1,153/1,158** and DOM **678/678** unchanged. **Closed in Phase 711** ([finding 711](docs/findings/711-a-view-kept-its-name-without-its-tag.md)): the clause said a typed-array instance keeps its name when the tag is deleted, and that `%TypedArray%.prototype` carries an own data tag. Both were measured on Node v22.22.3 and are wrong in one direction each. Node answers `[object Object]` for a view once the accessor is deleted, and the engine answered the view's name through a fallback to its internal slot; that fallback is removed. `%TypedArray%.prototype[Symbol.toStringTag]` is an accessor in both engines (Phase 675 made it one here). The collection tags and the tags §20.1.3.6 lists were measured on both engines and agree; they are unchanged.
