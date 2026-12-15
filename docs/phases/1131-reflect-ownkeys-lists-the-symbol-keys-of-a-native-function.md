# The symbol keys of a native function are in `Reflect.ownKeys`, the descriptors and `Object.assign`

**Phase 1131, [finding 1131](../findings/1131-assign-keys-asked-the-property-cell-for-the-symbols.md).**
The row "`Reflect.ownKeys` and `Object.getOwnPropertyDescriptors` leave out
`Symbol.species` on `Promise`, `Array`, `RegExp`, `Map` and `Set`"
([task](../tasks/1101-reflect-ownkeys-leaves-out-symbol-species.md)), found
by Phase 1101 while writing the key list the keyed promise combinators walk.
The whole of it: `assign_keys` (`src/js/BuiltinsObject.cpp`), the own-key
list behind `Reflect.ownKeys`, `Object.getOwnPropertyDescriptors` and
`Object.assign`, took its symbol keys from `object.property_cell()` — but a
native function keeps its few properties in the loose table beside its
payload until a cell is made for it, so on the five constructors whose cell
ordinary work never makes the list saw no symbol key at all.
`Symbol.species` was missing from `Reflect.ownKeys(Promise)`, `Array`,
`RegExp`, `Map` and `Set`, and a symbol written on a native function by hand
was missing from all three built-ins at once, where Node v22.22.3 answers
all three. `ArrayBuffer`, whose cell is made, was the one constructor that
listed it.

## What changed

- **`src/js/BuiltinsObject.cpp`**, `assign_keys`: the symbol keys now come
  from `own_table(object, false)` — the read `js_own_property_keys` (the
  list the Phase 1101 combinators walk) and `Object.getOwnPropertySymbols`
  were already taking — instead of from `property_cell()` alone. For
  anything with a cell, `own_table` returns that cell's own table, so the
  ordinary-object, array, wrapper and script-function answers do not move;
  for a native function whose properties are still loose, the loose table
  is read. The `enumerable_only` filter (`Object.assign` copies only the
  enumerable symbols; `Reflect.ownKeys` reports every one) and the order —
  every string key, then the symbols in creation order — are the code that
  was there. `own_table` moved above `assign_keys`, which is the only
  reason it is in this phase's diff at all: the function was defined below
  its new caller.
- **`tests/suites/1131-reflect-ownkeys-lists-the-symbol-keys-of-a-native-function.cpp`**:
  the six constructors' `Reflect.ownKeys` ends with `Symbol.species`,
  listed once and last; a symbol written on a native function is listed,
  described and copied; the species accessors are non-enumerable and are
  not copied; an ordinary object, an array, a script function and their
  orders are what they were; the symbols of a native constructor come in
  creation order. Every answer is pinned against Node v22.22.3.

## The measurements

- **Node v22.22.3**, the row's reference, before and after: the engine's
  `Reflect.ownKeys(Promise)` answered `length, name, prototype, …, race`
  and now answers `…, race, Symbol(Symbol.species)`, species last on all
  six, `Promise[Symbol('x')] = 1` is listed after the species and copied
  by `Object.assign({}, Promise)`, and
  `Object.getOwnPropertyDescriptors(Promise)` carries both symbols — each
  answer as Node answers it. `Object.assign({}, Array)` still copies no
  symbol (the species accessors are non-enumerable), as Node does not.
- **test262**, the whole of `built-ins`, `language` and `annexB`
  (`tools/conformance/run_test262.py --binary before=… --binary now=…`, the
  binaries of `main` and of this tree): 47,967 tests run, 830 skipped
  (modules), 39,185 pass before, 39,185 after — 0 gained, 0 lost. The
  pinned test262 asks none of the questions this row measures; the row's
  oracle is Node.
- **The battery**, on this tree:
  `make -j2 test` — all 1,022 engine suites pass, with 114/114 cross-origin
  checks; `make conformance` 1,973/1,973 (everyday 90/90);
  `make js-conformance` 1,154/1,158 (everyday 90/90, 0 crashes, 0 timeouts);
  `make dom-conformance` 678/678 (everyday 68/68); `make url-conformance`
  1,188/1,188; `make wpt` 9,570/9,824 subtests, 254 as listed, 0 unlisted;
  `make xml-conformance` 1,718/1,718 (261 canonical forms, 2,585
  documents); `make diff-trees` 1,500 trees equal in each of its four runs;
  `make diff-xml` 4,000 documents, 0 DIFFER (13 where Expat and libxml2
  disagree, this engine with Expat on 12 of them), 3,000/3,000 round trips.
- **The seven fuzz targets, on the plain build** (`build-asan/litebird` is
  CI's, so `make fuzz` as one target cannot run here):
  `fuzz_parser.py` 400 mutations, 0 findings; `fuzz_pipeline.py` 400 runs
  (150 HTML inputs through layout+render, 100 malformed/valid image cases),
  0 findings; `fuzz_xml.py` 600 mutations of 3,074 documents, 0 findings;
  `make fuzz-media` 2,400 cases clean; `make fuzz-color` 5,009 inputs,
  0 crashes; `make fuzz-brotli` 2,000 mutation inputs clean;
  `make fuzz-network` 57 curated cases and 150 mutations, 0 findings.
- **Time**: even. 12 alternating loads per binary of a loop of 5,000
  iterations over `Reflect.ownKeys` of an ordinary object, an array and a
  script function, `Object.getOwnPropertyDescriptors` of the object and
  `Object.assign({}, o)` — answers identical in the two builds — measure
  72.5 ms against `main`'s binary and 71.0 ms here (medians; 67–82 and
  66–82). A loop over the six constructors measures more here because the
  answers carry the symbols this phase adds: with four enumerable symbols
  written on `Promise`, `Object.assign({}, Promise)` now copies four where
  `main`'s copied none.
- The suite passes alone and under `make -j2 asan-suite` with no ASan/UBSan
  findings (run after the push of this tree).

## What is still open

- Nothing of the row. The symbol-key questions of the key list are one
  answer everywhere now: `Reflect.ownKeys`, `Object.getOwnPropertyDescriptors`,
  `Object.assign`, `Object.getOwnPropertySymbols` and
  `js_own_property_keys` all read the same table through the same door.
- The test262 gaps that need `Proxy`, `BigInt` syntax or `$262` are named
  by their own rows and are unchanged here.
