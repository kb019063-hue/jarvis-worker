# Call-frame allocation and the trampoline each took half of the measurable speedup

**Finding 836.** Measuring the Phase 836 call-path work in two commits separated
two costs inside Litebird's tree-walker call overhead (Task 77,
`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`):

1. **Frame/argument allocation and setup** (`m_env_pool`, `m_args_pool`,
   `ScriptOrModuleScope` duplicate/empty elision, `define_fresh`, and removing
   the `prepare` lambda for simple sync functions) moved a 7-rep interleaved run
   vs `main-a` (`3f8aba7b3`) by roughly half of the final gain:
   - `call`: 911.0 → 815.1 ms (**1.12×**, −95.9 ms)
   - `recursion`: 104.1 → 89.8 ms (**1.16×**, −14.3 ms)
   - `method`: 626.7 → 567.4 ms (**1.10×**, −59.3 ms)
   - Note that the first step alone *shrank* tail-shape recursion ceiling
     slightly (`2,808` → `2,740`) because `invoke_function` grew from 432 to
     512 bytes when its async `JsValue thrown` local shared the frame with the
     sync branch.

2. **Direct same-interpreter dispatch in `eval_call` plus splitting out
   `invoke_sync_function`** doubled the speedup on all three call cases while
   also recovering and expanding the native recursion ceiling:
   - `call`: **1.25–1.26×** (11-rep full suite: 918.4 → 729.7 ms vs `main-a`,
     913.4 → 731.4 ms vs `main-b`) and **1.23×** in two 31-rep focused batches
     (901.9 → 730.5 ms, 900.9 → 734.5 ms)
   - `recursion`: **1.30–1.32×** (105.2 → 81.0 ms / 103.7 → 78.7 ms; 31-rep
     104.5 → 79.2 ms, **2.9× Node**)
   - `method`: **1.15–1.17×** (604.6 → 525.8 ms / 609.3 → 522.8 ms; 31-rep
     603.7 → 523.8 ms, **17.0× Node**)
   - `total`: **1.10×** across both 11-rep suites (3627.1 → 3310.2 ms and
     3623.7 → 3305.6 ms), with the four non-call cases flat (`1.00×–1.03×`,
     matching the `0.99×–1.04×` self-noise measured between `main-a` and
     `main-b`).
   - Native recursion depth grew from **2,071 / 2,070 → 2,422** (+351 levels on
     `d(n) = 1 + d(n - 1)`) and **2,807 → 3,493** (+686 levels on
     `d(n) = d(n + 1)`), because `invoke_sync_function` drops back to 432 B
     static and direct dispatch skips both `JsValue::call_with_this` and the
     `std::function` wrapper frame created by `make_function`.

## Why `call_with_this` cost so much

Every plain `f(a, b)` inside `eval_call` was crossing a type-erased boundary
built for native built-ins and cross-realm calls:

1. `JsValue::call_with_this` saved and restored a thread-local `CallContext`
   (`CallContextScope`), copying both `this_val` and `callee` into TLS.
2. It performed an indirect call into the `std::function` installed by
   `make_function`.
3. That lambda immediately called `JsValue::take_call_context` to move
   `this_val` and `callee` back out of TLS, checked `alive`, bumped
   `closure->shared_from_this()`, and called `invoke_function`.

Across the entire codebase, `FunctionData::node` is only assigned inside
`JsInterpreter::make_function` (`src/js/JsEval.cpp`). Checking
`fd->node && fd->native_fn && !fd->is_async && !fd->is_generator` together with
a bounded 8-hop walk checking whether `fd->closure` reaches `this->m_global_env`
separates same-interpreter sync script functions from bound functions, native
built-ins, and foreign-realm functions with zero extra fields on `JsEnvironment`
or `JsValue`.

## What remains

Even after cutting ~20% off `call` (730 ms for 1,000,000 calls, ~730 ns/call),
the tree-walker is still **22–24× slower than Node v22.22.3** on `call` (and
**17×** on `method`). Each recycled call still clears and re-inserts `Binding`
structs containing uninterned `std::string` names (`"this"`, `"a"`, `"b"`),
walks AST nodes recursively, and runs linear name lookups inside `run_function_body`.
Closing the remaining order of magnitude requires either slot-indexed local
bindings / string interning or finishing the bytecode VM (Task 79).

## Subtle guards discovered while implementing

- **Parameter-name collisions on `define_fresh`:** `function f(arguments)` and
  sloppy duplicate parameters (`function f(a, a)`) collide with earlier own
  bindings on a brand-new frame. `define_fresh` on `params[0]` / `params[1]`
  must be gated by `!node.uses_arguments` and `p1 != p0`.
- **Whole-suite Test262 ledger note (observed, not edited here):** On untouched
  `3f8aba7b3` (`origin/main` `471467b7c`), `built-ins language annexB` at
  `2e58f87d8350` measured `37,958 / 47,967 pass (79.1%) [fail 10001 skip 8]`
  for both `before` and `now` (0 diff). `docs/metrics.json` is not touched by
  this PR because it was not claimed.
