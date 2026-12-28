# Finding 901 — `~CallDepthGuard()` and x86-64 `sret` blocked every tail call in `evaluate()` and `eval_call()`

Status: **resolved** in Phase 901 (`docs/phases/901-tail-call-js-eval-and-sync-call-frames.md`).
Row 97 (`docs/tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md`) dropped
from **4,055 B** (3,028 B on `ca31675c6`) to **208 B per JS call level**,
lifting `d(n)` from **2,421** to **19,997** levels on an 8 MiB stack (hitting
`kMaxCallDepth = 20000`, above Node v22.22.3's 9,636 cold / 15,656 warmed).

## The finding

Prior task notes assumed `evaluate()`'s switch arms already tail-called into
`combine_binary`, `eval_call`, and the other expression helpers, leaving frame
shrinkage as the only lever short of spawning a bigger-stack thread. Disassembly
(`objdump -dr build/js/JsEval.o`) showed **not a single arm tail-called** —
every dispatch emitted `call`, not `jmp`, pinning **nine** C++ frames totaling
3,024 B on every level of `d(n)`:

1. **Destructor barrier (`~CallDepthGuard()`).** `evaluate()` constructed a
   `CallDepthGuard` whose destructor decrements the thread-local counter after
   the callee returns. That both prevented sibling tail calls and burned ~4
   guard ticks per JS call level, capping `d(n)` at 4,998 even under
   `ulimit -s 16384`.
2. **Hidden `sret` return barrier (`sizeof(JsValue) == 88`).** Even after
   replacing `CallDepthGuard` with the destructor-free `js_check_stack()` (and
   moving locals into scoped blocks), an intermediate build still dropped only
   to **913 B/level** (8,038 levels) because GCC's tail-call pass refused to
   emit `jmp` for *any* function returning the 88-byte non-trivial `JsValue`
   by value — even `eval_call()`, a 16-byte pass-through with zero locals.
3. **Caller-destroyed `shared_ptr` argument barrier.** On the Itanium C++ ABI,
   passing `std::shared_ptr<const AstNode>` or `EnvPtr` by value forces the
   caller to destroy the argument on return, keeping `eval_call_identifier`'s
   336 B (or `eval_call_member`'s 448 B) of callee/receiver/args locals pinned
   across the recursive call.

Alongside those three ABI barriers, `exec_list_impl` copied an 88-byte
`JsValue before_value = frame.completion` on every statement of every function
body even though `frame.track_completion` is always `false` inside functions,
and `combine_binary` kept an 88-byte `JsValue left` live across `right` even
when `left` was already known to be an 8-byte `double`.

## Why it matters

Switching the hot dispatchers to `void ..._into(..., JsValue& out)` (explicit
output reference, no hidden `sret`), checking `js_check_stack()` in `eval_into`,
draining `eval_call_*`'s `fn`/`this_val` and recycling `args` before handing
`{node, env, script}` across a `thread_local PendingSyncCall` to
`enter_pending_sync_call_into(out)`, and passing only `double` into
`eval_binary_num_left_into` turned every dispatch into a genuine `jmp`. A
recursive level of `d(n)` fell from nine live frames (**3,024 B**) to two
(**160 + 48 = 208 B**), verified directly at `ulimit -s 4096` (3,142,784 B /
15,090 levels = **208 B/level**) and `ulimit -s 2048` (1,038,896 B / 4,975
levels = **209 B/level**).

## Performance caveat caught by paired benchmarking

An initial `eval_into` split routed `Assign`, `Update`, `Member`, `Index`, and
`Unary` through a second `[[gnu::noinline]]` switch (`eval_other_into`), called
`lookup_identifier()` through a temp `JsValue`, missed `%` and `&` in the
numeric fast path, and ran `CallDepthGuard` in both `prepare_sync_call` and
`enter_pending_sync_call_into`. That regressed tight non-recursive loops by
7–21% (`bench_js_core.py` total `0.90×`). Keeping those five arms in
`eval_into`'s switch, writing `try_lookup_identifier` straight into `out`,
handling right-hand numeric literals and `% & | ^` directly, and guarding
`prepare_sync_call` only for `!simple_sync` turned every benchmark green
(15-rep paired median: `recursion` **1.38×**, `call` **1.23×**, `loop`
**1.10×**, `method` **1.08×**, `array` **1.06×**, `global` **1.05×**,
`property` **1.03×**, total **1.10×**) at the exact same **208 B/level**.

## Residual

Indirect calls through `Function.prototype.call` / `apply` still traverse the
native builtin trampoline (`invoke_sync_function`) rather than
`enter_pending_sync_call_into`; they rose from **1,687** to **3,341** levels on
8 MiB (vs 19,997 for direct identifier/method calls).
