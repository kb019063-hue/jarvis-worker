# The global object's `[[Delete]]` agrees with its own `[[GetOwnProperty]]`, since Phase 431

**The global object's `[[Delete]]` agrees with its own `[[GetOwnProperty]]`, since Phase 431** ([`docs/phases/431-two-answers-from-one-object.md`](docs/phases/431-two-answers-from-one-object.md), [finding 431](docs/findings/431-the-descriptor-and-the-delete-disagreed.md)): §9.1.1.4 makes exactly two things non-configurable — `undefined`/`NaN`/`Infinity` (§18.1.1-§18.1.3) and a `var`/function **a script** declares at the top level — and every library global §17-§26 defines is `{writable: true, enumerable: false, configurable: true}`. This engine had it backwards: it marked every engine-declared binding non-configurable and refused all of them in `[[Delete]]`, while `[[GetOwnProperty]]` derived `configurable` from **`!is_readonly`** — right for `undefined`, wrong for every function, and right by coincidence for one name out of three. So `Object.getOwnPropertyDescriptor(globalThis, "Object").configurable` was `true` and `delete globalThis.Object` was `false`, two answers from one object. `JsEnvironment::is_configurable_binding` is now the one table (`is_permanent` for the three values and for `hoist_var`'s declarations, `is_builtin` for the library, neither for an implicit global), asked by both paths, and a configurable delete calls **`remove_own`** — Node makes the bare name a `ReferenceError` afterwards, so a boolean alone would have traded one disagreement for a worse one.

**The lesson, and it is Phase 414's again:** the Phase 404 suite asserted *both* halves of the contradiction twenty lines apart, under a header saying every expectation was measured against Node — which answers `true` to both. One line was measured and the other written from what the engine did, and the header's credibility covered for it.

**A test asserting two things that cannot both be true is a red flag in the shape of a green tick.** Red on three engines, each a different assertion: as it was (`:49`), descriptor fixed but `[[Delete]]` still refusing (`:49`), and `true` without removing the binding (`:50`).

**Closed in Phase 690** ([finding 690](docs/findings/690-the-implicit-global-was-already-configurable.md)): the open clause said a sloppy implicit global (`zz = 3`) still reported `configurable: false`. It does not on `main`: #421 has landed, the creation site (`src/js/JsEval.cpp`, around `define_script_global`) uses the binding table, and `tests/suites/431-global-configurable.cpp` asserts `true,true,true` for writable, enumerable and configurable and that `delete globalThis.zzImplicit` is `true`. Measured in this phase against Node v22.22.3: an implicit global at top level and one made inside a function both report `configurable=true writable=true enumerable=true`, a property assigned through `globalThis` the same, and `delete` removes each. The declared `var` stays `configurable=false` as §9.1.1.4 requires.

## Files

`include/litebird/js/JsInterpreter.hpp` (`Binding::is_permanent`, `is_configurable_binding`, `define_script_global`, `hoist_var`), `include/litebird/js/Heap.hpp` (`own_property_hook`), `src/js/JsInterpreter.cpp` (`install_global_object_hooks`), `src/js/BuiltinsObject.cpp` (`descriptor_for`'s global branch)

## Described in

ECMA-262 §9.1.1.4, §18.1.1-§18.1.3, the Note under §18.1; `tests/suites/431-global-configurable.cpp`, `404-global-object-owns-its-globals.cpp`

## Note

**`configurable` is not `writable`.** Answering one attribute from another is how a wrong answer looks measured. Ask the binding, in one function, and make `[[Delete]]` remove what it says it removed
