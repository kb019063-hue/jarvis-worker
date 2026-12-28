# A class field on a frozen or closed object throws, and a private name is installed once, since Phase 651

**A class field on a frozen or closed object throws, and a private name is installed once, since Phase 651** ([phase](docs/phases/651-a-field-is-not-an-assignment.md), [finding](docs/findings/651-the-field-that-was-written-where-the-language-throws.md)): a public field is §7.3.14 `DefineField` step 9.b — `CreateDataPropertyOrThrow` — so a class whose own field froze or sealed the receiver, and a subclass whose parent constructor closed it, stop with a TypeError instead of writing the field silently; the engine wrote fields with `define_property`, which answers nothing about the object's integrity level, and all three cases succeeded where Node v22.22.3 throws. `create_data_property` itself gained §10.1.9.1 step 1.a.ii, so a writable own property on a non-extensible object takes a write and a non-writable, frozen or accessor property refuses it, where before the helper refused by `extensible` alone.

**And the other way:** a private name goes through §7.3.14 `PrivateFieldAdd` / §7.3.16 `PrivateMethodAdd`, which look in `[[PrivateElements]]` and not in the property table, so a closed or frozen object takes a private field and a private method perfectly well — but their step 1 refuses a name the object already carries, and the engine had no step 1: an object a parent gave back (`return o`) was branded again on a second `new C(o)` with it, where the language throws. `define_private`/`define_private_accessor` now refuse a second installation, with `reinstall` for the one case that is not one: a getter's second half, and a static member on the constructor the engine has just made.

## Files

`src/js/JsEval.cpp` (`initialize_fields`), `src/js/JsValue.cpp` (`create_data_property`, `define_private`, `define_private_accessor`), `include/litebird/js/JsValue.hpp`

## Described in

`docs/phases/651-a-field-is-not-an-assignment.md`, ECMA-262 §7.3.14 (`DefineField`, `PrivateFieldAdd`), §7.3.16 (`PrivateMethodAdd`), §10.1.9.1 and §10.1.9.2

## Note

29 checks in `tests/suites/651-class-fields-on-closed-objects.cpp`, Node v22.22.3 alike on all 29. test262 `language/statements/class/elements built-ins/Object built-ins/Reflect` **5,027/5,149 → 5,033/5,149 (+6)** and the whole suite **15,402 → 15,408/15,686**, none lost; `make test` **666/666** and **114/114**, JS conformance **1,153/1,158** and DOM **678/678** unchanged. **Still open:** and read before changing these — the public field's rule and the private one pull in opposite directions on the same receiver, so a patch that reads only one of the two paragraphs gets the other backwards. The first attempt here refused a private field on a non-extensible object; Node installs it. The probe that shows it is `class B { constructor() { Object.preventExtensions(this); } } class D extends B { #p; }`, with and without `= 1`, since `#p;` is a field whose value is `undefined` and not the absence of one.
