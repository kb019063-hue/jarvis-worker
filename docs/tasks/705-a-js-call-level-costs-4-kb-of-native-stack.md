# A JavaScript call level costs 4,055 bytes of native stack, and that is what caps recursion

**Still open:** every one of the numbers below is measured and none of it is fixed.

`function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }` reaches **1,839–1,850**
levels in this engine and **8,000–9,999** in Node v22.22.3 on the same box with
the same 8 MiB stack. `make js-conformance` shows it as one of the five cases
it still fails, `functions.dat: deep recursion` — `d(2000)` is `2000` on Node
and `RangeError: Maximum call stack size exceeded` here.

**It is not the guard.** `JsInterpreter::CallDepthGuard` caps at
`kMaxCallDepth = 20000`, and `stack_is_exhausted()` (`common/StackLimit.hpp`)
compares the live frame address against `stack_floor()`: with `ulimit -s` 8192
that is `top - (limit - offset)` for `limit` 8,384,512 bytes and a 1 MiB
`kStackReserveBytes`, giving **7,334,512 bytes of headroom** (probe:
`detail::current_stack_pointer() - stack_floor()`). 7.33 MB ÷ 1,850 levels is
4,055 bytes a level; it is the *bytes*, not the counter, that stops at 1,850.

**The measurement, in full.** Instrumenting `invoke_function`'s switch to print
`detail::current_stack_pointer()` at the 4th and the 1,804th call of one
`d(1880)` run gives `delta = 7,298,544` bytes over 1,800 levels —
**4,054.7 bytes per JS call level**. Node spends about 800. The units a level
crosses, in the order they nest:

```
invoke_function                  392 B
  prepare (lambda)                —
    exec_list_impl               152 B
      evaluate                   392 B
        eval_conditional          —
          eval_binary             —
            eval_call            696 B
              std::function native_fn (make_function's fd.native_fn)
                                        -> invoke_function again
```

**Iteration is not affected the same way.** A `while (i < n) { i = i + 1; }`
runs 30,000 iterations without complaint, because `exec_while` evaluates its
condition in C++ and a statement costs no JS level; only *depth* costs. A loop
whose body recurses once per level fails at 2,300 levels, which is the same
4 KB a level.

**The ceiling scales with the stack, and that is not where the limit is.** The
same `d(n)` bisection on the same binary under different process stack limits:

| `ulimit -s` | deepest `d(n)` before Phase 728 | after Phase 728 |
| ---: | ---: | ---: |
| 8 MiB (default) | 1,838 | 1,914 |
| 16 MiB | 3,944 | 4,109 |
| 32 MiB | 4,998 | 4,998 |

So `kStackBudgetBytes` and `kStackReserveBytes` are not the ceiling — the
whole stack minus the reserve is, and raising the budget on an 8 MiB process
changes nothing. Growth stops paying near 4,750, where `kMaxCallDepth`'s
~5,200-level equivalent (20,000 guard increments at ~3.85 a level) appears.
**Enlarging the stack therefore cannot reach Node's 9,636**; the rest has to
come from bytes per level.

Against Node v22.22.3 on the same 8 MiB stack: **9,636** levels, i.e. **761
bytes a level**, against this engine's 4,055 before Phase 728 and 3,830 after.

**What a fix would be.** The three ways, in the order worth trying:
1. **Fewer native units per level.** `evaluate`'s arms already tail-call into
   `eval_binary`/`eval_call`/`eval_conditional`, and `eval_call` is 696 B by
   itself. Folding the expression arms into `evaluate` (or giving `eval_call` a
   smaller frame — its locals are `Args` vectors and a `JsValue` apiece) buys
   depth in proportion.
2. **A larger budget.** `kStackBudgetBytes` is 64 MiB but the process stack is
   8 MiB, so nothing can grow until the interpreter's own recursion runs on a
   thread with a bigger stack (the VM already spawns worker threads; a
   `pthread_attr_setstacksize` on the script thread is the shape).
3. **The bytecode VM's frames**, which are its own — but the VM is a separate
   row and not every script compiles.

Any of the three wants the same before/after: `d(n)`'s ceiling, the
`deep recursion` case in `make js-conformance`, and `bench-js-core`'s
`recursion` and `call` medians (Phase 455's precedent: `call` 650.3 → 609.7 ms,
1.07×, claimed only on a repeated batch because this host moves ±20%).

**Measured in passing and worth knowing:** `stack_floor()` is recomputed per
expression (`js_check_stack`), which row 63 lists as ~2% of a profile and
"caching it unproven"; the reserve and budget are in
`include/litebird/common/StackLimit.hpp` and are not per-build (an ASan build's
frames are ~8× fatter, so its ceiling is proportionally lower — Phase 691's
sibling work measured 4,055 B here and the same script's ASan ceiling would be
about 230).

**Phase 728** ([phase](../phases/728-a-js-call-reaches-node-depth.md),
[finding](../findings/728-the-hot-call-frame-carried-a-cold-arm.md)) took the
largest of the ten frames: `eval_call` carried the `super.m()` arm's two
`JsValue`s and its three-way `std::string` message, which no ordinary call
executes. It is now `eval_super_member_callee`, `eval_call` is **696 → 536 B**,
and the ceiling **1,838 → 1,914**. The suite is
`tests/suites/728-a-js-call-reaches-node-depth.cpp`, which holds the ceiling at
`>= 1850` and fails on the reverted tree.

**Phase 744** ([phase](../phases/744-a-recursion-level-pays-one-binary-frame.md),
[finding](../findings/744-the-binary-hop-paid-a-frame-that-passed-its-arguments-on.md))
took the named step and the two cold blocks beside it: `eval_binary`'s
pass-through frame is deleted — `evaluate`'s Binary arm tail-calls
`combine_binary` directly, so the `+` of a recursion level costs one frame,
not two — the §10.4.4 `arguments` block is `make_arguments_object`, and the
`import()` arm is `eval_import_call`. Measured: **3,830 → 3,525 bytes a
level**, the ceiling **1,914 → 2,081**, `recursion` 193.4 → 160.5 ms on a
31-rep batch (1.20×), and `functions.dat: deep recursion` — `d(2000)` is
`2000` — **passes**: the corpus is 1,153/1,158 → 1,154/1,158. The `native_fn`
hop is measured as the row asked: the `std::function` invoker and the lambda
body inline into `call_with_this` (208 B) plus `JsValue::call` (48 B) — about
256 B, and not where the remaining gap lives. `eval_call`'s not-a-function
refusal also moved out (`throw_not_a_function`) and bought **no** bytes:
`eval_call` is 592 B before and after, and what sizes it is unproven. The
suite is `tests/suites/744-a-recursion-level-pays-one-binary-frame.cpp`.

**Still open:** 3,525 B a level against Node's 761. The accounted frames sum
to ~2,500 of it (invoke_function 432, exec_list_impl 208, exec 208, evaluate
384, combine_binary 160, eval_call 592, eval_arguments 256, call_with_this
208, call 48); the rest is the `prepare` lambda's out-of-line copy (384 B
emitted; whether a level pays it is the compiler's inlining decision), the
guards and scopes, and alignment. Matching Node at all is a redesign of how
`evaluate` recurses per expression, not a frame-size problem; running the
interpreter's recursion on a thread with a larger stack (way 2 below) is
untried, and the ceiling still stops paying near 4,750, where
`kMaxCallDepth`'s ~20,000-guard increments appear.

## Files

`src/js/JsEval.cpp` (`invoke_function`, `evaluate`, `eval_call`,
`eval_conditional`, `combine_binary`, `make_arguments_object`,
`eval_import_call`), `include/litebird/js/JsInterpreter.hpp`
(`CallDepthGuard`, `kMaxCallDepth`), `include/litebird/common/StackLimit.hpp`
(`kStackReserveBytes`, `kStackBudgetBytes`, `stack_floor`)

## Described in

`tests/js-conformance/functions.dat` (`#name deep recursion`); Phase 204 and
finding 208 (`docs/phases/204-the-tree-walker-pays-for-names-it-already-found.md`)
for the call-frame cost this shares a subject with; row 63 of the table; Phase
455's `call` benchmark precedent

## Note

Measure the ceiling, not one run: bisect `d(n)` between 100 and 4,000 (about
ten `js.eval` calls) because a single script that fails at 2,000 says nothing
about where the limit is. And do not read a frame size out of `objdump` alone —
`invoke_function` disassembles to 392 B yet a level costs 4 KB, because a level
is seven units; the stack-pointer delta at two known depths is the only honest
number. `tools/conformance/measure_js_call_frame.py` is the probe used here.
