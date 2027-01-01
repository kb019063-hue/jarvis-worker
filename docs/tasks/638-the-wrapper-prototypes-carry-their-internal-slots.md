# The wrapper prototypes carry their internal slots since Phase 638

**The wrapper prototypes carry their internal slots since Phase 638** ([phase](docs/phases/638-wrapper-prototypes-carry-their-internal-slots.md), [finding](docs/findings/638-the-prototypes-that-were-the-type-they-prototyped.md)): realm initialisation made `Number.prototype`, `Boolean.prototype`, `String.prototype` and `Symbol.prototype` with the same `make(object_proto)` it makes a plain object with — no class and no internal slot. Every wrapper *instance* gets both in `js_to_object`, which is why `new Number(5)` was always right and only the four prototypes were bare. So `js_wrapped_primitive`, the one function every wrapper method reads, took its `default:` branch and threw: `Number.prototype + 0`, `Number.prototype.toFixed(2)`, `Boolean.prototype.toString()`, `String.prototype.charAt(0)` and `String.prototype.toString()` were `TypeError`s where every other engine answers `0`, `"0.00"`, `"false"`, `""` and `""`; `String.prototype.length` was `undefined`; `Object.prototype.toString.call(x)` said `[object Object]` for all four; and `JSON.stringify(Number.prototype)` was `{}`. Now the class and the slot are set where the prototypes are created — `[[NumberData]]` of `+0` (§20.1.3.7), `[[BooleanData]]` of `false` (§20.3.3), `[[StringData]]` of `""` and the own non-writable `length` of 0 with no index properties (§22.1.3), and for `Symbol.prototype` the class and `Symbol.toStringTag` = `"Symbol"` with no `[[SymbolData]]` at all (§20.5.1.2).

## Files

`src/js/JsOps.cpp`, `tests/suites/638-wrapper-prototypes-carry-their-internal-slots.cpp`

## Described in

`docs/phases/638-wrapper-prototypes-carry-their-internal-slots.md`, ECMA-262 §20.1.3.7, §20.3.3, §22.1.3, §20.5.1.2 and §20.1.3.6 (`Object.prototype.toString`)

## Note

Closed for the prototypes: the new suite is **62/62** and Node v22.22.3 answers all 62 alike; test262 `built-ins/Boolean built-ins/Number built-ins/String` **1,536/1,614 → 1,593/1,614 (+57)** and `built-ins/Object built-ins/Date built-ins/RegExp built-ins/Array built-ins/JSON built-ins/Symbol` **8,921/9,247 → 8,922/9,247**, none lost; `make test` **656/656** and **114/114**, JS conformance **1,153/1,158** and DOM **678/678** unchanged. Still open in those directories: BigInt literals (16 tests) and the `$262` harness object (5) — both already named rows — plus `Number("…")` of exotic white space in `S9.3.1_A2/A3`. `Symbol.prototype` earns its brand from the tag rather than a class, as Node does; only a script that deletes the tag first can tell, and what it sees is recorded in the phase.
