# Phase 901 — tail-call JS expression dispatch and synchronous call frames (3,028 → 208 B/level)

Task: row 97 of the Open tasks table, "A JavaScript call level costs 4,055
bytes of native stack, and that is what caps recursion"
([task](../tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md)). Finding
901 ([finding](../findings/901-sret-and-depth-guard-blocked-every-eval-tail-call.md));
agent Fulmar.

## 1. Baseline and root cause

On `main` (`ca31675c6`, after Phases 728, 744, and 836), the official probe
`python3 tools/conformance/measure_js_call_frame.py` measured **2,421 levels**
and **3,028 bytes per JS call level** on the default 8 MiB stack (7,330,336 B
headroom), against Node v22.22.3's **9,636** cold (**761 B/level**; **15,656**
warmed up) on the same host. Under `ulimit -s 16384`, recursion still hit an
artificial ceiling of **4,998** levels because `evaluate()` pushed its own
`CallDepthGuard`, consuming ~4 of `kMaxCallDepth = 20000` ticks per JS call.

Summing `-fstack-usage` across the nine nested frames of one `d(n)` level
(`function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }`) accounted for 3,024 of
the 3,028 bytes (99.9%):

- `invoke_sync_function` (432 B) + `run_function_body` (224 B) +
  `exec_list_impl` (208 B) + `exec` (208 B)
- `evaluate` (384 B × 3 = 1,152 B across `Conditional`, `Binary`, `Call`)
- `combine_binary` (160 B) + `eval_call` (640 B, `dynamic,bounded`)

Inspecting `objdump -dr build/js/JsEval.o` showed **zero** sibling tail calls
(`call`, not `jmp`) in `evaluate()` and `eval_call()` for three distinct
reasons (detailed in finding 901):

1. `CallDepthGuard`'s destructor (`--depth()`) had to run after every helper
   call in `evaluate()`.
2. `sizeof(JsValue) == 88` returns via a hidden x86-64 SysV `sret` pointer, so
   GCC's tail-call pass refused sibling `jmp` even on a 16-byte pass-through
   with zero locals (`eval_call` → `eval_call_identifier`).
3. Passing a `std::shared_ptr` by value on the Itanium C++ ABI destroys the
   argument in the caller, blocking `eval_call_*` from dropping its callee/args
   locals before entering the callee body.

## 2. The change

Two engine files edited: `include/litebird/js/JsInterpreter.hpp` and
`src/js/JsEval.cpp`.

- **`void ..._into(..., JsValue& out)` tail-call evaluation path.** `eval_into`,
  `eval_binary_expr_into`, `eval_binary_num_left_into`,
  `eval_binary_short_circuit_into`, `eval_call_into`,
  `eval_call_identifier_into`, `eval_call_member_into`,
  `eval_call_general_into`, and `enter_pending_sync_call_into` return `void`
  and write into the caller's `JsValue& out`. `evaluate()` and `eval_call()`
  remain thin wrappers so external callers are unchanged.
- **Destructor-free stack probe & expression tail loop in `eval_into`.** Where
  `LITEBIRD_HAVE_STACK_PROBE` is defined (Linux/macOS), `eval_into` uses
  `js_check_stack()` (matching `exec()`); platforms without native stack
  bounds keep `CallDepthGuard`. `CallDepthGuard` stays on function/program
  entry (`enter_pending_sync_call_into`, `invoke_sync_function`,
  `invoke_function`, `run_program`, `call_legacy_function`), so `kMaxCallDepth`
  counts actual JS call levels (1 tick per level instead of ~4). `Conditional`
  and `Sequence` loop inside `eval_into` via `[[gnu::noinline]]` `eval_truthy`
  and `eval_discard`; `&&`/`||`/`??` loop inside
  `eval_binary_short_circuit_into` and tail-call `eval_into`.
- **8-byte numeric-left binary frame (`eval_binary_num_left_into`, 48 B).**
  `eval_binary_expr_into` evaluates the left operand into a scoped `JsValue`,
  extracts `double`, destroys `left`, and sibling-tail-calls
  `eval_binary_num_left_into`, leaving only an 8-byte `double` (no 88-byte
  `JsValue`s) live across `right`. Fast-path operators cover `+ - * / % & | ^`
  and numeric comparisons; right-hand numeric literals (`i + 1`, `n === 0`,
  `x % 1000003`, `i & 255`) evaluate without an extra hop; non-numeric operands
  fall through to `apply_binary`.
- **Zero-frame synchronous call dispatch (`PendingSyncCall` →
  `enter_pending_sync_call_into`, 160 B).** `eval_call_identifier_into`,
  `eval_call_member_into`, and `eval_call_general_into` (outside `eval`)
  prepare the callee environment in `prepare_sync_call`, publish `{node, env,
  script}` into a `thread_local PendingSyncCall` only on the final non-throwing
  moves, destroy `fn`/`this_val` and immediately recycle `args` into
  `m_args_pool`, then sibling-tail-call (`jmp`) `enter_pending_sync_call_into`,
  which drains the slot into local RAII guards before taking `CallDepthGuard`
  (so `RangeError` overflow unwinding leaves the slot empty and recycles `env`).
  Single-`return` function bodies run `gc_stress_point()` and call `eval_into`
  directly without allocating `Frame`, `exec_list_impl`, or `exec`.
- **Smaller statement & indirect-call frames.** `exec_list_impl` (208 → 48 B)
  splits completion tracking (`before_value`, 88 B) into `exec_list_tracked`,
  so function bodies never reserve or copy an 88-byte `JsValue` per statement.
  `exec` (208 → 64 B) tail-loops untracked `If` and single-statement
  non-lexical `Block` and isolates cold arms. `exec_return_stmt` (144 → 32 B)
  writes directly into `frame.return_value` via `eval_into`. `exec_var_decl`
  (472 → 272 B) splits `with`-scope binding out and shares one `JsValue` slot.
  `eval_arguments_into` (200 → 112 B) moves `Spread` out and writes directly
  into `values.back()`. `invoke_sync_function` (432 → 320 B) moves special
  slots, non-simple setup, and derived-constructor finalization out of line.

`objdump -dr build/js/JsEval.o` confirms `jmp` sibling tail calls across
`eval_into` → `eval_binary_expr_into` → `eval_binary_num_left_into` and
`eval_into` → `eval_call_into` → `eval_call_identifier_into` →
`enter_pending_sync_call_into`. One `d(n)` level now leaves **only two frames**
live on the stack: `enter_pending_sync_call_into` (**160 B**) +
`eval_binary_num_left_into` (**48 B**) = **208 B**.

## 3. Measurements (same host, x86-64 Linux, `-O2`)

### Official probe (`python3 tools/conformance/measure_js_call_frame.py`)

| `ulimit -s` | Baseline `ca31675c6` | Phase 901 | Stack headroom | Headroom / ceiling |
| ---: | ---: | ---: | ---: | ---: |
| 2,048 KiB | — | **4,975** | 1,038,896 B | **209 B/level** |
| 4,096 KiB | — | **15,090** | 3,142,784 B | **208 B/level** |
| 8,192 KiB (default) | 2,421 (3,028 B/level) | **19,997** | 7,334,000 B | ≤ 367 B (capped by `kMaxCallDepth = 20000`) |
| 16,384 KiB | 4,998 (capped by 4× guard) | **19,997** | 15,718,688 B | capped by `kMaxCallDepth = 20000` |

Against task 705's baseline (**1,838 levels**, **4,055 B/level**), a JS call
level is **19.5× smaller** (**14.6× smaller** than `ca31675c6`'s 3,028 B/level,
and **3.66× smaller** than Node v22.22.3's 761 B/level).

### Recursion ceilings across call shapes (default 8 MiB stack)

| Pattern | Baseline (`ca31675c6`) | Phase 901 | Gain | Node v22.22.3 (warmed) |
| --- | ---: | ---: | ---: | ---: |
| `d(n)`: `return n === 0 ? 0 : 1 + d(n - 1)` | 2,420 | **19,997** | **8.26×** | 15,656 (9,636 cold) |
| `dl(n)`: `return n === 0 ? 0 : dl(n - 1) + 1` | 2,555 | **19,997** | **7.83×** | — |
| `g(n)`: `if (n === 0) return 0; return 1 + g(n - 1)` | 2,772 | **14,305** | **5.16×** | 15,656 |
| `t(n)`: `return n === 0 ? 0 : t(n - 1)` | 2,950 | **19,997** | **6.78×** | 15,656 |
| `o.m(n)`: `return n === 0 ? 0 : 1 + this.m(n - 1)` | 2,419 | **19,996** | **8.27×** | 15,655 |
| `f(a, b)`: `return a === 0 ? b : f(a - 1, b + 1)` | 2,950 | **19,996** | **6.78×** | 13,915 |
| `l(n)`: `return n === 0 ? 0 : (1 && l(n - 1))` | 2,420 | **19,997** | **8.26×** | 15,656 |
| `s(n)`: `return n === 0 ? "" : "x" + s(n - 1)` | 2,419 | **12,716** | **5.26×** | 15,658 |
| `a(n)`: `var x = n === 0 ? 0 : a(n - 1); return x + 1` | 2,419 | **8,974** | **3.71×** | 15,656 |
| `r(n)`: `for (var i=0; i<1; i++) if (n>0) return 1 + r(n-1)` | 2,321 | **8,974** | **3.87×** | 12,287 |
| `c.call(null, n - 1)` (indirect builtin trampoline) | 1,687 | **3,341** | **1.98×** | 15,658 |

### Paired A/B `tools/bench/bench_js_core.py` (15 alternating reps vs `ca31675c6`)

| Case | Baseline | Phase 901 | Speedup | Ratio to Node |
| --- | ---: | ---: | ---: | ---: |
| `global` | 533.9 ms | **507.1 ms** | **1.05×** | 11.4× |
| `loop` | 370.6 ms | **338.1 ms** | **1.10×** | 9.4× |
| `property` | 869.7 ms | **842.5 ms** | **1.03×** | 21.7× |
| `call` | 734.1 ms | **596.8 ms** | **1.23×** | 18.0× |
| `recursion` | 80.2 ms | **58.2 ms** | **1.38×** | 1.8× |
| `array` | 167.9 ms | **158.6 ms** | **1.06×** | 3.7× |
| `method` | 518.4 ms | **478.4 ms** | **1.08×** | 14.4× |
| **total** | **3,274.8 ms** | **2,979.9 ms** | **1.10×** | median 11.4× |

Note: indirect `Function.prototype.call` / `apply` still traverses the native
builtin trampoline (`std::function` → `invoke_sync_function`) and reaches 3,341
levels (up from 1,687).

## 4. Verification

- Unit suite added: `tests/suites/901-tail-call-js-eval-and-sync-call-frames.cpp`
  (covers all recursion shapes, `RangeError` overflow recovery, default-param
  recursion/throws, self-deleting GC safety, §13.3.6.1 evaluation order, direct
  vs indirect `eval` masking, `try/finally` return-slot preservation, numeric
  binary fast paths, `with`, optional chaining, classes, `arguments`, spread,
  Ackermann, and completion tracking; ASan-aware thresholds).
- `make -j1 test`: **871/871** suites passed; cross-origin suite **114/114** passed.
- `make js-conformance`: **90/90** everyday probe, **1,154/1,158** full corpus (0 crashes, 0 timeouts).
- Differential edge script against Node v22.22.3: exact match.
- `build/litebird --gc-stress=42:16`: deep recursion + self-deleting function passed (`300,300,300,40`).
- `python3 tools/ci/check_suites.py`: 481 suite files OK.
- `python3 tools/ci/check_docs.py`: 0 failures.
- Single-suite `asan-suite` (`SUITE=tests/suites/901-tail-call-js-eval-and-sync-call-frames.cpp`): recorded on PR #901 after push.
