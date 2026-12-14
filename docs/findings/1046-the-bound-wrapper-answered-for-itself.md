# Finding 1046 — the bound wrapper answered for itself

`js_is_constructor` asked the function's own payload whether it could be
constructed. For a bound function that is the wrong question: `bind` makes a
native function with `forwards_construct` set, so the answer was yes for
every target, and §10.2.3 says a bound function has [[Construct]] exactly
when its target does.

The wrong answer showed up before `new` reached anything. ClassDefinitionEvaluation
asks `IsConstructor(superclass)` at §15.7.14 step 5.f and only then reads
`superclass.prototype` at step 5.g, so with a bound arrow taken for a
constructor this engine went on and read a `prototype` the language never
reads:

```js
var b = (() => {}).bind();
Object.defineProperty(b, 'prototype', { get: function () {
    throw new Error('PROTOTYPE REACHED'); } });
class C extends b {}
// Node v22.22.3: TypeError · here, before: Error: PROTOTYPE REACHED
```

`Reflect.construct((() => {}).bind(), [])` and `new ((() => {}).bind())()`
were accepted for the same reason. A bound **constructor** was, and is,
right: `new F.bind()()` constructs `F` and forwards `new.target`, and
`instanceof` on a bound function walks the target's `prototype`.

The target was already kept, in `Extra::bound_target`, shared for
`instanceof` (`OrdinaryHasInstance` step 3 reads the same reference). The fix
asks it: `js_is_constructor` returns the target's answer for a bound
function before it looks at the wrapper's own payload, through a new
`JsValue::has_bound_target()`.

**Verified.** `make suite SUITE=a_bound_function_is_not_a_constructor`
passes, and the suite fails on the unfixed engine at its first assertion
(built from `58d2b05b` with the three source files reverted, run by hand) —
so it is the defect it holds, not a description of the fix. Full set:
962 engine suites pass.

**Not measured by test262.** The four test262 cases this was found on
(`language/statements/class/subclass/superclass-{arrow,generator,async,async-generator}-function.js`)
still fail, now with `Proxy is not defined` — each ends on a `Proxy` case
that this engine does not have. The two halves each test before reaching
the `Proxy` are what the suite asserts instead.
