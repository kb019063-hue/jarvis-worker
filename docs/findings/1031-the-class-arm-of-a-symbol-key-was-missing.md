# Finding 1031 — The class arm of a symbol key's `SetFunctionName` was missing, and the order it runs in

- **Phase:** [1031 — A class is named from the symbol key it is written under](../phases/1031-a-class-is-named-from-the-symbol-key-it-is-written-under.md)
- **Task:** [A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.](../tasks/a-definition-names-the-function-it-makes-and-a-spread-of-a.md)
- **Date:** 2026-12-09, amended 2026-12-10

## Root cause

Four arms of §10.2.9 `SetFunctionName`, on `main` at `a65a8f5`, found one probe at
a time — and then a fifth thing, which the first attempt at the fix introduced and
a watch caught.

**The class arm of an object literal's symbol-keyed property.**
`eval_object_literal` evaluates a symbol-keyed value and calls `name_function` with
`defined_name(key, &key_value, "")` — inside an `if` on the value being a
`Function` with no name of its own. A class is not that `NodeKind`, so
`({[s]: function () {}})[s].name` was `[a]` and `({[s]: class {}})[s].name` was `""`.

**`Symbol("")` read as `Symbol()`.** `defined_name` spelled the key `[` +
`symbol_description_text()` + `]` only when that text was not empty, so a
`Symbol("")` key contributed nothing: the language names a function under one `[]`,
and only a `Symbol()` names it `""`. The two print alike (`Symbol()`), which is why
the text was the wrong test; `JsValue::symbol_without_description`, the flag Phase
399 added, is the right one.

**The key a class field is named after.** A static field's initialiser, and an
instance field's in `initialize_fields`, were named after `member.key` and after a
string in `field_keys`. For a computed string key both are the key; for a symbol key
both are the engine's internal spelling, `@@sym:1`, so `class C { [s] = class {} }`
named its class `@@sym:1`.

**The order, which the first fix got wrong.** `define_class` named the class as
soon as it was made and ran the static fields after; naming it *again* from the key,
after the fields, took a `static name = "f"` away. A watch's page of 1,566
questions found it: `({[k]: class { static name = "f" }})[k].name` answered `[d]`
where the browser and `main` answer `f`, on twelve lines, and a second version of
the fix that named the class before the fields but *assigned* `name` (`name_function`
writes the entry in place) still lost it, because a class's `name` is not writable
and an assignment is refused where §10.2.9's DefinePropertyOrThrow is not.

The order the language fixes is §15.7.14's: step 20 defines every method and
accessor, step 26 performs `SetFunctionName` for the class, step 31 runs the static
fields and static blocks in source order. A static method called `name` is therefore
an own `name` *before* step 26 (`class Named { static name() {} }` keeps its method,
which is test262's `fn-name-static-precedence`), and a static field or block called
`name` comes *after* it and is the last word. A class written as the value of a
property is the third case — Node names a string-keyed one `function` (its static
method) and a symbol-keyed one `[d]` — and a class written as a binding's value is
the first.

A sixth thing, not a defect but the trap under the fix: a private field's stored key
carries a serial prefix (`\x011:#field`) so that `#f` in two classes is two slots.
Handing that key to `defined_name` named a private static field `\x011:#field`,
which test262 caught at once (`static-field-anonymous-function-name.js`, "1 pass in
before and not in now").

## The fix

`src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`:

- `eval_object_literal`: the symbol-keyed branch evaluates the class with the key
  as the definition's name (`evaluate_named(…, /*name_from_definition=*/true)`)
  instead of renaming the finished value;
- `defined_name`: `symbol_without_description()` decides, not an empty text;
- `define_class` / `initialize_fields`: a static field's initialiser is named with
  `defined_name(key, its computed value)`, an instance field's from a `field_keys`
  that now holds two rows a field, and a private one by the spelling written;
- `define_class`: the static fields and blocks are gathered and run after
  §10.2.9's name, in source order; `set_method_name` is the definition
  `{writable: false, enumerable: false, configurable: true}` that §10.2.9 asks for;
  and two facts the member loop records — a static member called `name`, and a
  static field or block called `name` — decide whether the name is defined, and by
  what (`cls->name` for a class that wrote one, the property key only for the
  `name_from_definition` form, the inferred name otherwise).

The one signature change is `define_class`'s and `evaluate_named`'s new
`name_from_definition` parameter, with a default, so every other caller is as it
was.

## Bite proof

`tests/suites/1031-a-symbol-keyed-property-names-its-class.cpp` holds 28 segments,
every one recorded from Node v22.22.3, over: the object literal's four values and
its accessor; a static field, computed field and static block called `name`; a
declared class, a class written as a value, and a static getter called `name`; a
name inferred from a binding and from a destructuring default; static, instance and
two private fields; and the spellings that were already right. On `main`'s binary
the probe answers nine segments wrong — `[a]||||get `, `#p|\x0118:#i`, and
`@@sym:1|k|[a]` among them — and with the change it matches Node segment for
segment.

test262's scoreboard moves by one test, `language/expressions/object/fn-name-class.js`,
with 0 in before and not in now over the whole suite (15,448 → 15,449). The
regressions the first attempt caused — `fn-name-static-precedence` and the six
`language/statements/class/dstr/*fn-name-class` tests — are gone.
