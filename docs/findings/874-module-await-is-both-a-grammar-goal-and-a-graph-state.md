# Module `await` is both a grammar goal and a graph state

Supporting ES2022 top-level `await` exposed three subtle interactions that a
wrapper-only change would have gotten wrong:

**1. An `async function*()` link stub loses synchronous-prefix ordering.**
Synchronous modules in `ModuleGraphEngine` wrap their body in `function*()` and
advance once to `yield;` during linking so `function` declarations hoist and
live export getters attach before evaluation begins. Changing that wrapper to
`async function*()` looked tempting, but `JsInterpreter::eval_yield` awaits its
operand in async generators (`AsyncGeneratorYield`). That extra microtask would
have deferred a TLA module's synchronous prefix past synchronous sibling modules
(`b, a1, a2, entry` instead of Node v22.22.3's `a1, b, a2, entry`). Splitting
instantiation into `JsInterpreter::instantiate_async_module` — calling
`prepare_function_env` synchronously at link time and `run_async_body` at
evaluation time — preserves synchronous-prefix ordering, hoisted cyclic
functions, TDZ checks, `Function.prototype.toString()`, and `yield` rejection
without spawning a generator thread until evaluation actually starts.

**2. `if (required->async_evaluation)` sits outside the `else` branch in `InnerModuleEvaluation`.**
During Tarjan SCC traversal (ECMA-262 §16.2.1.5.2.1 step 12.d), checking
`required->async_evaluation` only when `required` is *not* `Evaluating` breaks
cycles where a synchronous module `A` imports a TLA module `B` that imports `A`:
`A` would run synchronously before `B` resumed. Checking `async_evaluation`
unconditionally for every visited dependency causes `A` to wait on `B` while
`B` sees `A`'s uninitialized lexical export in TDZ (`b1 | b2 y=ReferenceError | a x=20`),
matching Node v22.22.3.

**3. `await` reservation and unhandled-rejection timing are separate from expression parsing.**
In a `Module` goal, `await` is an `AwaitExpression` only at the top level and
inside `async` functions, yet it is a `ReservedWord` *everywhere* in the module,
including nested non-async function declarations, named function expressions
(`const f = function await() {}`), parameters, class field initializers, and
static blocks. Separately, host callers (`dom::execute_module_script` and module
`Worker` startup) must mark `evaluation_promise` handled and attach their
`Promise::subscribe` reaction *before* `JsScriptScope` exits and runs the
microtask checkpoint, otherwise a microtask-immediate TLA rejection is reported
twice (once as `unhandledrejection` and once as an uncaught error).

**Note on `JsValue::ensure_function_data()` and `EventLoop::run_until_idle()`.**
Calling `ensure_function_data()` on a `JsType::NativeFunction` overwrites the
`NativeFn` variant with an empty `FunctionData{}` (making the trigger a silent
no-op). And calling `EventLoop::default_loop().run_until_idle()` in a unit suite
that has a live timer advances process-wide `m_clock_skew`, which causes the
later legacy suite `test_event_loop_and_timers` (comparing against raw
`steady_clock::now()`) to miss its 10 ms deadline.
