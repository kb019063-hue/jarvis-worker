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

## Files

`src/js/JsEval.cpp` (`invoke_function`, `evaluate`, `eval_call`,
`eval_conditional`, `eval_binary`), `include/litebird/js/JsInterpreter.hpp`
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
