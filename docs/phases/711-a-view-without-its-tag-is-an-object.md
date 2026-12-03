# Phase 711 — a typed array without its tag is an Object

**Finding:** [`docs/findings/711-a-view-kept-its-name-without-its-tag.md`](../findings/711-a-view-kept-its-name-without-its-tag.md)

Row 80 of "Open tasks" (its text is [`docs/tasks/668-tostringtag-is-asked-first-for-every-receiver.md`](../tasks/668-tostringtag-is-asked-first-for-every-receiver.md))
listed as open a measured difference between the engine and Node for typed
arrays. Its claim about Node was backwards. On Node, deleting
`%TypedArray%.prototype[Symbol.toStringTag]` makes a view `[object Object]`;
the engine kept the view's name through a fallback to its internal slot.

## What changed

`src/js/BuiltinsObject.cpp`, `object_tag`: after the `@@toStringTag` lookup
finds nothing, a value answers `"Object"`. The fallback to the typed-array
slot is removed, and its comment now says why.

The rest of the row's clause was already true on `main`. Phase 675 made
`%TypedArray%.prototype[Symbol.toStringTag]` an accessor named
`get [Symbol.toStringTag]`, and Node has the same shape (accessor, not
enumerable, configurable, no setter). No constructor prototype has an own tag,
in either engine.

## The suite

`tests/suites/711-typed-array-tag-is-an-accessor.cpp` checks the accessor's
shape and name, the views' tags, the sloppy and strict write, a replaced
getter, and the deletion. Its expectations were taken from Node. Built with the
change reverted, it fails on `a view without the tag is an Object:
[object Uint8Array] !== [object Object]`.

## Checks

```
make test                     730/730 suites
js-conformance                1,153/1,158 (unchanged)
dom-conformance               678/678 (unchanged)
test262, before vs now (same tree, change stashed then applied):
  built-ins/Object/prototype/toString, TypedArray, TypedArrayConstructors, Symbol
                              2,330 tests: 0 gained, 0 lost
  built-ins/Object, Map, Set, Date, RegExp, Error, Promise
                              7,312 tests: 0 gained, 0 lost
probe, engine vs Node v22.22.3: identical after the change
```
