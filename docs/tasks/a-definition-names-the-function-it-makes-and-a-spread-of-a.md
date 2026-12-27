# A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.

**A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** Phase 159 (`docs/phases/159-a-definition-names-the-function-it-makes.md`, finding 164) gave §15.4.4/§15.4.5 SetFunctionName its three forms: a symbol key contributes `[` + its description + `]` (and nothing when there is none), an accessor contributes `get `/`set `, and a grouped assignment target (`(f) = function () {}`) is *not* a named evaluation while the initialiser of a pattern/parameter is.

**Phase 1031 (finding 1031)** gave it the class arm, the two arms a class field
reaches, and the order they run in. `({[s]: class {}})[s].name` was `""` where Node
v22.22.3 answers `[a]`: `eval_object_literal`'s symbol-keyed branch renamed a
`Function` and nothing else, and a class's constructor is a function. `Symbol("")`
was read as `Symbol()` — `defined_name` tested the description's *text* for
emptiness, where the language names a `Symbol("")` key `[]` and only `Symbol()`'s
`""`, which `JsValue::symbol_without_description` (Phase 399's flag) tells apart.
`class C { [s] = class {} }` named its class `@@sym:1` on both of a field's paths,
because both used the engine's internal spelling of the key rather than the key's
own value. And the order: a class's own name is §15.7.14 step 26, between the
methods (step 20) and the static fields and blocks (step 31), so
`({[k]: class { static name = "f" }})[k].name` is `f` and
`class Named { static name() {} }` keeps its method — a watch found the first of
those broken in this phase's first attempt, and test262's `fn-name-static-precedence`
the second. See [the phase](../phases/1031-a-class-is-named-from-the-symbol-key-it-is-written-under.md).

**Still open in this family:** an anonymous callable in a *default export* — `export default function () {}` is named `default` by §16.2.3.6, and modules are not parsed here; ~~and `Symbol.prototype.description` on an undescribed symbol (`Symbol()` answers `""` here, the language `undefined` — one line in `BuiltinsObject.cpp`, and test262's `Symbol/prototype/description/*` is the oracle)~~ **Done in Phase 399** ([`docs/phases/399-symbol-description.md`](docs/phases/399-symbol-description.md), [finding 399](docs/findings/399-the-description-was-an-own-property.md)). It was **not** one line: the description was stored in the symbol's *property table*, which made it an own property (`hasOwnProperty(Symbol('x'), 'description')` was `true`, and `getOwnPropertyNames` listed it — test262's `is-not-own-property.js` asks exactly this), and a table of `std::string` had no way to spell "no description" distinct from `Symbol("")`. It rides in the value's `Extra` block now — `symbol_description` and a `symbol_has_no_description` flag, set only for `Symbol()` and `Symbol(undefined)` — with `symbol_description_text()` as the one place printing and property-key hints read it. My first attempt put the flag in the property table under its own key, which made `hasOwnProperty(Symbol(), '@@noDescription')` true: an observable key added to fix an observable key, caught by a probe written for it. test262 15,168 → **15,177 (+9, 0 broken)**, `built-ins/Symbol` 65 → 66 of 98 (seven description cases, including `is-not-own-property`), `language` unmoved, `make test` 454/454. ~~Still open in `built-ins/Symbol`: `this-val-non-symbol.js` needs `Proxy`, which this engine has not~~ **no longer open: `built-ins/Symbol` is 98/98** (measured at Phase 1451 on the pinned corpus; `this-val-non-symbol` turned on the Proxy's revocation and revoke-through-trap sentences, [Phase 1416](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md), [finding](../findings/1416-the-built-ins-bypassed-the-traps-the-proxy-landed-outside-them.md))

## Files

`src/js/JsEval.cpp` (`defined_name`, `name_function`), `src/js/JsParser.cpp` (`explicitly_grouped`), `src/js/BuiltinsObject.cpp` (the symbol description getter)

## Described in

Phase 159 / finding 164; `language/expressions/object/fn-name-*`, `language/statements/class/definition/fn-name-*`

## Note

`defined_name` is the one place the rule lives now; a new definition site calls `name_function` rather than passing a hint to `make_function`, because the parser pre-names every method and a hint only reaches a function with no name. Check the two `evaluate_named` callers in `JsEval.cpp` (`eval_assign` and the default-value paths) before touching it: the assignment half is gated on `explicitly_grouped`, and the parameter/pattern half deliberately is not
