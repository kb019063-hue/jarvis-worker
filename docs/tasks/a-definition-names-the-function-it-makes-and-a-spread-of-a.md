# A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.

**A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** Phase 159 (`docs/phases/159-a-definition-names-the-function-it-makes.md`, finding 164) gave §15.4.4/§15.4.5 SetFunctionName its three forms: a symbol key contributes `[` + its description + `]` (and nothing when there is none), an accessor contributes `get `/`set `, and a grouped assignment target (`(f) = function () {}`) is *not* a named evaluation while the initialiser of a pattern/parameter is.

**Still open in this family:** an anonymous callable in a *default export* — `export default function () {}` is named `default` by §16.2.3.6, and modules are not parsed here; ~~and `Symbol.prototype.description` on an undescribed symbol (`Symbol()` answers `""` here, the language `undefined` — one line in `BuiltinsObject.cpp`, and test262's `Symbol/prototype/description/*` is the oracle)~~ **Done in Phase 399** ([`docs/phases/399-symbol-description.md`](docs/phases/399-symbol-description.md), [finding 399](docs/findings/399-the-description-was-an-own-property.md)). It was **not** one line: the description was stored in the symbol's *property table*, which made it an own property (`hasOwnProperty(Symbol('x'), 'description')` was `true`, and `getOwnPropertyNames` listed it — test262's `is-not-own-property.js` asks exactly this), and a table of `std::string` had no way to spell "no description" distinct from `Symbol("")`. It rides in the value's `Extra` block now — `symbol_description` and a `symbol_has_no_description` flag, set only for `Symbol()` and `Symbol(undefined)` — with `symbol_description_text()` as the one place printing and property-key hints read it. My first attempt put the flag in the property table under its own key, which made `hasOwnProperty(Symbol(), '@@noDescription')` true: an observable key added to fix an observable key, caught by a probe written for it. test262 15,168 → **15,177 (+9, 0 broken)**, `built-ins/Symbol` 65 → 66 of 98 (seven description cases, including `is-not-own-property`), `language` unmoved, `make test` 454/454. Still open in `built-ins/Symbol`: `this-val-non-symbol.js` needs `Proxy`, which this engine has not

## Files

`src/js/JsEval.cpp` (`defined_name`, `name_function`), `src/js/JsParser.cpp` (`explicitly_grouped`), `src/js/BuiltinsObject.cpp` (the symbol description getter)

## Described in

Phase 159 / finding 164; `language/expressions/object/fn-name-*`, `language/statements/class/definition/fn-name-*`

## Note

`defined_name` is the one place the rule lives now; a new definition site calls `name_function` rather than passing a hint to `make_function`, because the parser pre-names every method and a hint only reaches a function with no name. Check the two `evaluate_named` callers in `JsEval.cpp` (`eval_assign` and the default-value paths) before touching it: the assignment half is gated on `explicitly_grouped`, and the parameter/pattern half deliberately is not
