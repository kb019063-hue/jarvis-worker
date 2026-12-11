# A mapped `arguments` object is walked by its iterator, not off its elements

Phase 1015, finding 1015
([finding](docs/findings/1015-the-fast-path-answered-a-snapshot.md)).

## What was wrong

`js_iterate` — the one walk every `for…of`, spread and `Array.from` goes
through — takes a fast path for a built-in iterable: if the value is an array,
its `@@iterator` is still the function object this realm installed, and
`%ArrayIteratorPrototype%.next` is still the one `install()` wrote, the walk
reads `length` and each index off the value directly. A **mapped** `arguments`
object satisfies all three:

- `make_arguments_object` builds it with `make_array`, so `is_array()` is true
  and it has dense elements;
- §10.4.4.7 gives it the same function object as `%Array.prototype.values%`;
- its `next` is the installed one.

But a mapped place is not its element. Since Phase 950 a mapped place and its
parameter are one binding in the environment, and `MappedArguments::get`
answers a name read from the binding. The element vector is the snapshot taken
when the call was entered. So the loop and the object disagreed:

```
(function (a, b) { for (var v of arguments) { log(v); if (v === 1) b = 9; } })(1, 2)
    Node v22.22.3:  1, 9
    here, before:   1, 2
```

`b = 9` and `arguments[1] = 9` are the same write, into the binding; neither
touches `array_elements`, which exists to be the *unmapped* answer.

## What changed

One predicate in `src/js/JsOps.cpp`, `reads_places_directly`, asked by
`js_iterates_as_builtin()` and by `method_is_installed()`: an
`ObjectClass::Arguments` that carries a `MappedArguments` exotic is never
walked off its elements, so the loop takes the protocol, whose `next` reads
the place by name and therefore the binding. A plain array and an **unmapped**
`arguments` object (strict, or sloppy with non-simple parameters) keep the
fast path, because for them the elements *are* the places.

The protocol needed no change. This is a refusal, not a repair.

## How it was verified

```
make -j2 build/test_suite
python3 tools/ci/one_suite.py ./build/test_suite \
    tests/suites/1015-a-mapped-arguments-is-walked-by-its-iterator.cpp
    → one_suite: 1 suite(s) passed, each alone
make test                                   → All 942 engine test suites passed
make -j2 asan-suite SUITE=tests/suites/1015-...cpp   → PASSED
make js-conformance                         → 1154/1158 (99.7%)
make dom-conformance                        → 678/678 (100.0%)
python3 tools/conformance/run_test262.py \
    --binary before=/tmp/litebird-main --binary now=build/litebird
    → 15448 → 15448 of 15,686; 0 gained, 0 lost
python3 tools/conformance/run_test262.py \
    --binary before=/tmp/litebird-main --binary now=build/litebird \
    language/arguments-object language/eval-code \
    language/statements/for language/statements/for-of language/statements/for-in
    → 1743 → 1744 of 1,859, 1 gained, 0 lost
```

The regression gate: the same suite with `main`'s `JsOps.cpp` restored aborts
at its first assertion (line 31), so it is the fix it is holding and not the
tree it was written on.

Every expected string is Node v22.22.3's, run on the same source with
`new Function`/`-e`.

## Still open

The `arguments` object's `length` follows a place written past its end —
`(function () { arguments[3] = NaN; })()` leaves `length` 4 here where Node
keeps 3 — which is why `for-of/arguments-mapped-mutation.js`,
`arguments-unmapped-mutation.js` and two `language/arguments-object` tests
still fail. That is a row of its own:
[`docs/tasks/1015-an-arguments-length-is-raised-by-a-place.md`](docs/tasks/1015-an-arguments-length-is-raised-by-a-place.md).
