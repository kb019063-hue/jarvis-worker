# Public class fields are defined through a proxy

**A public class field is installed with `CreateDataPropertyOrThrow`
(§7.3.14 `DefineField` step 9.b) — that is, by `[[DefineOwnProperty]]` with
the full data descriptor — but `initialize_fields` in `src/js/JsEval.cpp`
writes it with `JsValue::create_data_property`, which writes the receiver's
own cell map directly.** On an ordinary receiver the two agree (Phase 651
built the refusal for closed/frozen receivers on that helper), but a
receiver that is a proxy is answered by neither: no `defineProperty` trap
fires, a trap that would throw or refuse is never asked, and the field
lands in the proxy's own cell where a `[[Get]]` through the proxy — which
answers from the target — cannot see it. `new C()` over a proxy-returning
base yields an instance whose fields read `undefined`.

Measured on the pinned test262 (2e58f87d8350), graded set 15,639/15,686:
`language/statements/class/elements/class-field-is-observable-by-proxy`
(expected the trap to record `f`, `3`, the target, in order) and
`language/statements/class/elements/public-class-field-initialization-is-visible-to-proxy`
(expected the throwing trap's error out of the constructor). Chromium 158
answers both as the standard writes them (probed: descriptor
`value,writable,enumerable,configurable`, a falsy trap a TypeError, a
throwing trap propagated, no `set` trap consulted).

The private half of the same two tests' neighbourhood is deliberately not
in this row: pinned test262's `nonextensible-applies-to-private` cases
expect `PrivateFieldAdd` to refuse a non-extensible receiver, but
Chromium 158 and Node v22.22.3 both still install — Phase 651 measured
and kept that behaviour, and this row does not reopen it.

## Files

`src/js/JsEval.cpp` (`JsInterpreter::initialize_fields`: a proxy receiver's
public field goes through `define_from_descriptor` with the full data
descriptor, the ordinary receiver keeps `create_data_property`),
`tests/suites/1512-public-class-fields-are-defined.cpp`

## Described in

Phase 1512 / finding 1512; ECMA-262 §7.3.14 `DefineField`,
§10.1.9.3 `CreateDataPropertyOrThrow`; test262
`language/statements/class/elements/class-field-is-observable-by-proxy.js`,
`language/statements/class/elements/public-class-field-initialization-is-visible-to-proxy.js`
at the pinned commit. Phase 651 (`docs/phases/651-a-field-is-not-an-assignment.md`)
for the ordinary-receiver half.
