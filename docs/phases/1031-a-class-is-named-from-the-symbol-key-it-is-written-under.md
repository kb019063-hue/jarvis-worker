# Phase 1031 — A class is named from the symbol key it is written under

- **Finding:** [1031 — The class arm of a symbol key's `SetFunctionName` was missing, and the order it runs in](../findings/1031-the-class-arm-of-a-symbol-key-was-missing.md)
- **Task:** [A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.](../tasks/a-definition-names-the-function-it-makes-and-a-spread-of-a.md)
- **Suite:** `tests/suites/1031-a-symbol-keyed-property-names-its-class.cpp`
- **Pull request:** `#1031`
- **Date:** 2026-12-09 (mended 10 December after a watch sent it back)

## What changed

`src/js/JsEval.cpp` and one parameter in `include/litebird/js/JsInterpreter.hpp`.
Four things, three of them one rule — §10.2.9 `SetFunctionName` and the point in
§15.7.14 ClassDefinitionEvaluation at which it runs — and the fourth the order
that rule depends on.

### 1. A class written as the value of a symbol-keyed property (`eval_object_literal`)

Phase 159 gave the branch its function arm and never the class arm: the value was
evaluated and `name_function` was called only for a `Function`. A class is a
function, `defined_name` already spells its key, and the branch now evaluates the
class **with the key as the definition's name** (`evaluate_named(…, true)`) rather
than renaming it afterwards. That is not cosmetic: a static field called `name`
must come *after* the name from the key, and naming the finished value afterwards
took that field's value away (see §3).

### 2. `Symbol("")` read as `Symbol()` (`defined_name`)

`defined_name` decided "no description" by the description text being empty. A
`Symbol("")` key names its function `[]`; only a `Symbol()` names it `""`. The two
print alike and `JsValue::symbol_without_description` — Phase 399's flag — is the
test that tells them apart, so the text is no longer asked.

### 3. The order: methods, then the name, then the static fields (`define_class`)

This is what the first attempt at this phase got wrong, and a watch found it:
`({[Symbol("d")]: class { static name = "f" }})[Symbol("d")].name` answered `[d]`
where Chromium 158 and `main` answer `f` — twelve lines of the watch's 1,566-question
page. `define_class` named the class immediately after it was made, and then ran
every static field; a field called `name` was written but then overwritten by the
name from the key. The language's order is §15.7.14's: step 20 defines every
method and accessor, step 26 sets the class's own name, step 31 runs the static
fields and blocks. `define_class` now gathers the static fields and blocks and
runs them **after** the name, in source order, one environment each as before, and
`SetFunctionName` is a *definition* (`set_method_name`: `name` defined with
`{writable: false, enumerable: false, configurable: true}`), not an assignment, so
it is not refused by a `name` the parser gave a method.

Two facts the member loop records decide whether the name is defined at all:

- a **member** called `name` — a static method or a static accessor — is an own
  `name` before step 26 runs, and `SetFunctionName` leaves a class that has one
  alone. `class Named { static name() {} }` keeps its method, which is `main`'s
  answer, Node's, and test262's (`fn-name-static-precedence`);
- a static **field** or **block** called `name` runs after step 26, so nothing is
  defined at step 26 when one is to come, and the field is the last word.

Where the name comes from decides the third case. A class that wrote its own name
is named by it (`cls->name`); a name inferred from a binding, a parameter default
or a destructuring default is §10.2.9's and leaves an own `name` alone too
(`var C = class { static name() {} }` answers `function` in Node). A class written
as the **value of a property** is the exception: Node answers a string-keyed
property's class `function` (its static method) and a symbol-keyed one `[d]`, so
only the symbol-keyed branch (§1) asks for the definition form, and that is the
`name_from_definition` flag — the only signature change in the phase.

### 4. The key a class *field* is named after (`define_class`, `initialize_fields`)

`class C { [s] = class {} }` is a third definition site. A **static** field's
initialiser runs in `define_class` and was named after `member.key`; an
**instance** field's runs in `initialize_fields` from `field_keys`, a list of
strings the constructor carries. For a computed string key both are the key; for a
symbol key both are this engine's internal spelling (`@@sym:1`), so the class came
out called `@@sym:1`. `field_keys` now holds two rows a field — the key, and the
key's own value when it was computed — and both paths name the initialiser with
`defined_name`. A private field keeps the spelling it was written with (`#f`):
its stored key carries a serial prefix (`\x011:#field`) so that `#f` in two
classes is two slots, and the first attempt let that prefix reach `name`, which
test262 caught at once.

## Oracle

`tests/suites/1031-a-symbol-keyed-property-names-its-class.cpp`, one probe of 28
segments in six groups, every expected segment recorded from Node v22.22.3:
the object literal's four values and its accessor; the static-field/computed-field/
static-block `name` that the watch found; the own-`name` cases (a declared class, a
class written as a value, a static getter); a name inferred from a binding and from
a destructuring default; a static field, an instance field and two private fields
named from their keys; and what was already right.

On `main`'s binary the same probe answers 9 segments wrong —
`[a]||||get |…|#p|\x0118:#i|@@sym:1|k|[a]…` — and with the change it matches Node
segment for segment. `make suite SUITE=tests/suites/1031-a-symbol-keyed-property-names-its-class.cpp`
passes it alone.

## Verification

- `make -j2 test` — all 946 suites pass, the new one included.
- `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-base --binary now=build/litebird` — **15,448 → 15,449, 0 in before and not in now**.
  `language/expressions/object language/statements/class language/expressions/function built-ins/Function`
  6,285 → 6,286, 0 lost. The two tests that move are `language/expressions/object/fn-name-class.js`
  and `language/statements/class/dstr/fn-name-class.js`, which is this finding; the
  check that sends a class's own `name` back where it belongs is
  `language/statements/class/definition/fn-name-static-precedence.js`, which the
  first attempt at this phase lost and this one passes.
- The watch's own page (`nm`, 1,566 questions over seven places a value is written
  under a computed key × twelve keys × fifteen values, thirteen kinds of method,
  getter and setter, and ten places with no key): the twelve lines it lost are
  segments 7–12 of the suite, and they are `f` on this branch.
- `make js-conformance` 1154/1158 and `make dom-conformance` 678/678 — unchanged.
- `make -j2 asan-suite SUITE=tests/suites/1031-a-symbol-keyed-property-names-its-class.cpp`
  — the suite passes under the sanitizer build.

## What is still open

`export default function () {}`, the other arm of the task's own row, needs a
module parser and is untouched; the row stays open with this phase in it. The
error *message* a strict assignment to a non-writable `name` gives
(`Cannot set property 'name' of this object` where Node says
`Cannot assign to read only property 'name' of object`) is the engine's wording
everywhere, not this phase's, and is unchanged here.
