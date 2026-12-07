# Phase 836 — Recycled call frames, pooled argument buffers, and direct sync dispatch

Task 77 (`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`)
tracked the tree-walker's per-call overhead after Phase 455 reserved small-frame
binding capacity: `call` remained the slowest case relative to Node.js
(28.5× V8 on this host) because every non-escaping call still allocated a fresh
`std::shared_ptr<JsEnvironment>` (locking the global scope registry on entry and
exit), allocated a fresh `std::vector<JsValue>` for its arguments, copied a
`ScriptOrModuleRecord` onto the referrer stack even when identical or empty,
constructed a `prepare` lambda, ran linear `define()` scans over freshly created
frames, and routed same-interpreter script calls through
`JsValue::call_with_this` (saving and restoring a thread-local `CallContext`,
dispatching through `std::function`, and bumping `shared_from_this()` and AST
node refcounts).

This phase addresses those costs inside the two existing evaluator files
(`include/litebird/js/JsInterpreter.hpp` and `src/js/JsEval.cpp`), leaving the
remaining `Binding` representation (80 bytes, uninterned `std::string` name),
exotic property writes, stack-floor recomputation, and the bytecode VM open.

## What changed

1. **Bounded `JsEnvironment` free list (`m_env_pool`, cap 64, max `m_bindings.capacity()` 16)** —
   `acquire_env` pops a clean scope from the interpreter's pool when available
   and calls `reset_for_reuse(parent, is_var_scope, is_strict)`;
   `release_env` (invoked by `EnvRecycleGuard` *after* `~EnvScope` unwinds)
   returns a scope to the pool only when `m_alive` is true, `env.use_count() == 1`,
   `env->agent() == Heap::current_agent()`, and `env->is_recyclable(16)` (not a
   `with` scope, binding capacity `<= 16`, empty hash index / masked set /
   simple-catch name). `clear_for_pool()` drops all bindings, resets object
   fields and flags (`m_is_var_scope`, `m_is_with_scope`, `m_has_with_ancestor`,
   `is_simple_catch`, `gc_epoch`, `strict_mode`, `this_binding`), and unlinks
   `m_parent` iteratively so deep dead chains cannot overflow the native stack.
   Pooled scopes stay registered with the GC (avoiding spinlock churn) while
   retaining zero GC cells. Any escaping closure or suspended generator keeps
   `use_count() > 1` and is never recycled.

2. **Bounded argument-vector free list (`m_args_pool`, cap 64, max capacity 16)** —
   `eval_arguments` now delegates to `eval_arguments_into`, and `eval_call`
   uses `acquire_args` / `release_args` through an `ArgsGuard` so ordinary
   non-throwing and throwing calls reuse argument buffers without malloc/free.

3. **`ScriptOrModuleScope` duplicate/empty elision** —
   Takes `const ScriptOrModuleRecord&` instead of copying by value and skips
   push/pop (including `base_url` string copy) when pushing an all-default
   record onto an empty stack or an exact four-field match (`has_script`,
   `include_credentials`, `omit_credentials`, `base_url`) of `stack.back()`.
   Both `active_script_or_module()` and `m_script_or_module_stack.back()` reads
   (such as generator `spawn_frame`) observe identical stack top values.

4. **Simple synchronous fast path + cold `prepare_function_env`** —
   Splits `invoke_sync_function(const FunctionNode&, ...)` from async/generator
   setup in `invoke_function`, moves complex parameter/var/lexical/hoisted
   function setup out-of-line into `[[gnu::noinline]] prepare_function_env`,
   and uses `define_fresh` for `this`/internal slots and unique `params[0]` /
   `params[1]` (gated by `!node.uses_arguments` for `function f(arguments)` and
   `p1 != p0` for duplicate sloppy parameters).

5. **Direct same-interpreter dispatch in `eval_call`** —
   When `fn.function_data()` carries a non-null `node` and `native_fn`, is
   neither async nor a generator, and `owns_env(fd->closure.get())` confirms the
   closure reaches `this->m_global_env` within 8 parent hops, `eval_call` checks
   `m_alive` and invokes `invoke_sync_function` directly instead of copying
   `this_val` and `callee` into thread-local `CallContextScope` and calling
   through `std::function`. Bound functions (`node == nullptr`), native
   built-ins, cross-realm functions (distinct `m_global_env`), async/generator
   functions, and closures nested deeper than 8 hops continue through
   `fn.call_with_this`.

## Verification

Measurements on this 2-vCPU host against two copies of pre-change `main`
(`3f8aba7b3`, atop `origin/main` `471467b7c`), Node `v22.22.3`:

- **Self-noise check** (`main-a` vs `main-b`, 7 interleaved reps): `0.99×–1.04×`
  (`call` `1.01×`, `recursion` `1.00×`, `method` `1.04×`, `total` `1.01×`).
- **Full 7-case `bench_js_core.py`, 11 reps vs `main-a` / `main-b`:**
  - `call`: **918.4 → 729.7 ms (`1.26×`)** / **913.4 → 731.4 ms (`1.25×`)**
  - `recursion`: **105.2 → 81.0 ms (`1.30×`)** / **103.7 → 78.7 ms (`1.32×`)**
  - `method`: **604.6 → 525.8 ms (`1.15×`)** / **609.3 → 522.8 ms (`1.17×`)**
  - `global`, `loop`, `property`, `array`: `1.00×–1.03×` (within host noise)
  - `total`: **3627.1 → 3310.2 ms (`1.10×`)** / **3623.7 → 3305.6 ms (`1.10×`)**
- **Focused 31-rep batches (`bench_js_core.py --only ... --reps 31`):**
  - `call`: **901.9 → 730.5 ms (`1.23×`, 23.1× Node)** vs `main-a`;
    **900.9 → 734.5 ms (`1.23×`, 22.4× Node)** vs `main-b`
  - `method`: **603.7 → 523.8 ms (`1.15×`, 17.0× Node)** vs `main-a`
  - `recursion`: **104.5 → 79.2 ms (`1.32×`, 2.9× Node)** vs `main-a`
- **Native recursion depth** (bonus from skipping `call_with_this` and the
  `std::function` trampoline frame; `invoke_sync_function` stays 432 B static):
  - `d(n) = 1 + d(n - 1)`: **2,071 / 2,070 → 2,422** (+351 levels, +17.0%)
  - `d(n) = d(n + 1)`: **2,807 → 3,493** (+686 levels, +24.4%)
- **Whole Test262 (`built-ins language annexB`, commit `2e58f87d8350`):**
  `47,967` tests run (`830` module skips) — `before: 37,958 pass (79.1%) [fail 10001 skip 8]`,
  `now: 37,958 pass (79.1%) [fail 10001 skip 8]`, **0 regressions, 0 drift**.
- **Suites & oracles:** `make test` `829/829` passed + cross-origin `114/114`;
  `make js-conformance` `1154/1158` (`90/90` everyday); `make dom-conformance`
  `678/678`; `make conformance` `1973/1973`; `make url-conformance` `1188/1188`;
  `make xml-conformance` `1718/1718`; `make wpt` `9570/9824` (`0` unlisted);
  `make diff-trees` `4 × 1500/1500`; `make gc-oracle` `592` alive (`+0` across 5
  rounds); `make verify-gc-stress` `31/31` JS (`93/93` runs) + `678/678` DOM
  (`1356/1356` runs), `0` differences; ASan+UBSan on suite 836 (`make asan-suite`)
  passed cleanly. (`make diff-xml` could not run locally because `lxml` is not
  installed in the sandbox.)

## Suite

`tests/suites/836-recycled-call-frames-and-direct-dispatch.cpp`
(`recycled_call_frames_and_direct_dispatch_preserve_semantics`) covers sequential
0–5 arg recycling, missing/extra args, sloppy vs strict `this`, duplicate sloppy
parameters (`p1 != p0`), parameter named `arguments` and mapped/unmapped
`arguments`, 150 escaping closures across 400 non-escaping calls, default
parameter splits, lexical `let`/`const` body recycling and fresh TDZ, hoisted
inner functions, arrow lexical `this`/`arguments`, exception unwinding across
body/arguments/defaults, class constructors (no-`new` TypeError, base/derived
fields, `super()`, return override, missing-`super()` ReferenceError), bound
functions, native callbacks, `new Function`, deep closures (> 8 scope hops),
self-overwriting callees, direct `eval`, `with`, optional chaining, spread calls,
suspended generators across sync pool churn, large frames (> 16 bindings) and
arg lists (> 16 args), async resolution and default-throw promise rejection,
deep recursion and stack-overflow recovery, cross-realm calls across two
`JsInterpreter` instances, `ScriptOrModuleScope` elision/mismatch/unwind, and
flat GC `alive_cells` across repeated cycle churn.
