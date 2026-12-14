# Phase 1046 — a bound function is a constructor only when its target is

`class C extends (() => {}).bind() {}` read `prototype` off the bound
function, where the language asks whether it can be constructed and refuses
first. `new ((() => {}).bind())()` and
`Reflect.construct((() => {}).bind(), [])` were accepted for the same reason.

`js_is_constructor` (`src/js/JsOps.cpp`) answered from the function's own
payload, and a bound function's payload is a native function that
`forwards_construct` marked as constructible. §10.2.3 makes a bound
function's [[Construct]] its target's, and the target is already kept on the
value as `Extra::bound_target` — the reference `instanceof` walks. The
predicate now asks it, when it is there, before anything else.

## Verification

* `make suite SUITE=a_bound_function_is_not_a_constructor`: one suite
  passes; it fails at its first assertion on the engine before this change.
* `make -j2 all && make test`: 962 engine suites pass, 114 cross-origin
  checks, 0 failures.
* `make js-conformance`: 1154/1158 (99.7%), unchanged. `make verify-bytecode`:
  950/950 agree, 31/31 refused, 0 failures, unchanged.
* `python3 tools/conformance/run_test262.py`: 15,453 of 15,686, unchanged in
  the total — see below.

## Still open

The four test262 cases that found this
(`superclass-arrow-function.js` and its generator, async and async-generator
siblings under `language/statements/class/subclass/`) still fail, each on a
`Proxy` case at its end: the engine has no `Proxy`. What they ask before
that point is now right, and is asserted by the suite. A subclass of a
*revoked* proxy and the `superclass.prototype` getter that is a non-object
are also `Proxy`-only and remain. `private-class-field-on-nonextensible-objects`
in the same directory is a separate defect about private fields on a
non-extensible object, and is not this one.
