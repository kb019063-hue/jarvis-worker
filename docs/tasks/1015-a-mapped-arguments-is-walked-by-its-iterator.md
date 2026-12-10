# A mapped `arguments` object is walked by its iterator, not off its elements

**Done in Phase 1015** (this pull request's number): `js_iterate`'s fast path
read a mapped `arguments` object's dense elements, which are a snapshot of
the call's entry, so a parameter the loop body wrote was never seen by the
next step. `reads_places_directly` now answers no for an
`ObjectClass::Arguments` that carries a `MappedArguments` exotic, and both
`js_iterates_as_builtin` and `method_is_installed` ask it.

Measured on `main` at `1ebde4d` against Node v22.22.3:

| the script | Node | here, before |
| :--- | :--- | :--- |
| `(function (a, b) { for (var v of arguments) { log(v); if (v === 1) b = 9; } })(1, 2)` | `1`, `9` | `1`, `2` |
| `(function (a) { a = 9; return [...arguments].join(','); })(1, 2)` | `9,2` | `1,2` |
| `(function (a) { a = 9; return Array.from(arguments).join(','); })(1, 2)` | `9,2` | `1,2` |

`make test` **942/942** suites on `main` at `04a7292` (and **939/939** on
`1ebde4d` before the merge), the new one alone and in the whole run, and alone
under `make asan-suite`; `make js-conformance` **1,154/1,158** and
`make dom-conformance` **678/678** unchanged. test262, two builds: the whole suite of 15,686 tests run through both,
**15,448 → 15,448**, none gained and none lost — the change is not in the
default directories — and the directories it is in,
`language/arguments-object`, `language/eval-code`,
`language/statements/for`, `for-of`, `for-in`, **1,743 → 1,744** of 1,859, one
gained (`language/statements/for-of/arguments-mapped-aliasing.js`), none lost.

**Still open:** the second defect found beside this one, and not fixed here —
an `arguments` object's `length` follows a place written past its end:
`(function () { arguments[3] = NaN; })()` leaves `length` 4 here where Node
keeps 3 (`10.6-6-2.js`, `10.6-7-1.js`; the object also answers a `RangeError`
where those two expect a `TypeError` on the way). §10.4.4.1's `length` is
not an array's `length`; it is an own data property that nothing raises.

## Files

`src/js/JsOps.cpp` (`reads_places_directly`, asked by
`js_iterates_as_builtin` and `method_is_installed`),
`tests/suites/1015-a-mapped-arguments-is-walked-by-its-iterator.cpp`

## Described in

ECMA-262 §10.4.4.2 (the mapped argument exotic, and that a place mapped onto
a parameter is the binding, not the element), §10.4.4.7 (`@@iterator` is the
same function object as `%Array.prototype.values%`), §23.1.5.2 (the array
iterator reads `Get(O, ToString(index))`); Phase 950
(`docs/phases/950-mapped-arguments-partial-redefine.md`), which is the
mapping this got wrong; `tools/conformance/run_test262.py`

## Note

The protocol path is the correct one and was already right: `MappedArguments::get`
answers a mapped place from the binding, so the installed `next` — which reads
the place by name — needed no change. Only the "read the vector instead" shortcut
was wrong. Reverting `reads_places_directly` fails the new suite at its first
assertion.
