# Phase 744 — a recursion level pays one binary frame, and no frame for what it does not use

Task: row 69 of the Open tasks table, "A JavaScript call level costs 4,055
bytes of native stack, and that is what caps recursion" — the row Phase 705
opened and Phase 728 took its first step of. Finding 744; agent Bittern.

## 1. What was left, in the numbers Phase 728 recorded

After Phase 728 a JS call level cost **3,830 bytes** against Node v22.22.3's
**761**, and `d(n)` reached **1,914** levels on an 8 MiB stack. Its "what is
still open" named the next cheap target precisely: the `+` on a recursion
level paid **two** frames, `eval_binary` (96 B, measured 144 B at this tree's
`-O2`) and `combine_binary` (160 B), and `invoke_function`'s and the
`native_fn` hop's shares were unmeasured individually. `make js-conformance`
still failed `functions.dat: deep recursion`: `d(2000)` was a `RangeError`
because 1,914 < 2,000.

## 2. The change

Three relocations in `src/js/JsEval.cpp`, declared in
`include/litebird/js/JsInterpreter.hpp`, and one deletion:

- **The pass-through frame is gone.** `eval_binary` did nothing but test
  `left_chain >= 8` and call `combine_binary(expr, evaluate(left), env)` from
  a frame of its own. The test moved into `evaluate`'s `Binary` arm (three
  lines, tail-calling `eval_binary_chain` for long chains and
  `combine_binary` — whose body is unchanged — for short ones), and
  `eval_binary` is deleted. One binary operator on a recursion level costs
  one native frame now. The task's wording was "fold `combine_binary` into
  `eval_binary`"; the fold is realized by removing the middleman rather than
  by keeping a second copy of `combine_binary`'s body in step, which is the
  same bytes per level without the maintenance hazard.
- **The `arguments` object is `make_arguments_object`.** The §10.4.4 block
  inside `invoke_function` — ~50 lines carrying `std::vector<std::string>`
  parameter names and a `MappedArguments` shared pointer, and reached only by
  a function that reads `arguments` — moved to its own function, Phase 728's
  `eval_super_member_callee` precedent applied to `invoke_function`'s frame.
  `invoke_function` is **448 → 432 B** at `-O2`.
- **`import()` is `eval_import_call`.** The arm builds a `std::string`
  message and a rejected Promise, and no ordinary expression executes it; it
  pays rent no more. `evaluate` is **432 → 384 B**.
- **`eval_call`'s "is not a function" refusal is `throw_not_a_function`.**
  Measured, and recorded for honesty: **592 → 592 B, no change.** The frame
  is sized by other things (the argument vector, the direct-eval
  `EvalFrame` push), so the extraction bought no bytes here; it stays because
  the refusal is cold and the arm reads better for it.

Per-function frames (`-fstack-usage`, `-O2`): `invoke_function` 448 → 432,
`evaluate` 432 → 384, `eval_binary` 144 → gone, `combine_binary` 160
unchanged and now the only binary frame, `eval_call` 592 unchanged,
`make_arguments_object` 256 B and `eval_import_call` 432 B off every hot
frame.

## 3. The `native_fn` hop, measured as the row asked

The hop is `eval_call` → `JsValue::call` (48 B) → `call_with_this` (208 B),
where at `-O2` the `std::function` invoker *and* the `native_fn` lambda's
body are inlined — no separate fat frame hides behind the abstraction; the
hop costs about **256 B** of frame plus the `CallContextScope` (48 + 16). The
"unmeasured individually" item is measured: it is not where the remaining gap
to Node lives. A level's accounted frames now sum to roughly
invoke_function 432 + exec_list_impl 208 + exec 208 + evaluate 384 +
combine_binary 160 + eval_call 592 + eval_arguments 256 + call_with_this 208
+ call 48 ≈ 2,496 B against the measured **3,525**; the rest is the
`prepare` lambda GCC emitted at 384 B (its out-of-line copy — whether a level
pays it is the compiler's inlining decision), the guards and scopes, and
alignment. That residual is the next measurement's subject, not this one's.

## 4. Verification

- **The probe** (`python3 tools/conformance/measure_js_call_frame.py`):
  ceiling **1,914 → 2,081** levels, bytes per level **3,830 → 3,525**
  (−305 B, −8.0%), the same two-binary protocol as Phase 728 with
  `main`'s binary kept beside the change.
- **`make js-conformance`: 1,153/1,158 → 1,154/1,158 (99.7%)** —
  `functions.dat: deep recursion` (`d(2000)` is `2000`) passes; nothing else
  moved, 0 crashes, 0 timeouts.
- **Bench, 31-rep batches against `main`'s binary**
  (`tools/bench/bench_js_core.py --baseline`, the Phase 455 protocol):
  `recursion` **193.4 → 160.5 ms, 1.20× faster**; `call` 1,340.8 → 1,304.5 ms
  (1.03×, inside this host's ±20% run noise, claimed for nothing).
- `tests/suites/744-a-recursion-level-pays-one-binary-frame.cpp`: `d(2000)`
  is 2000 and the ceiling ≥ 2,000 in the normal build (the sanitizer build
  gets Phase 728's room and asserts `d(300)`); the number fast path,
  `apply_binary` fall-throughs, short-circuit evaluation order observed
  through a log (`1|0|3|1|4|0||6|7`), a nine-operator chain on the loop path
  and a two-operator one on the folded path; the `arguments` object's
  prototype, `@@iterator`, `length`, `callee` identity, the §10.4.4.2 mapping
  and strict mode's absence of it; and `import()` still answers a promise.
- `make -j2 test`: **758 engine test suites passed** (757 before; the suite
  count is the landing session's to publish), cross-origin suite 114 checks.
- test262 two-binary (`before=main`, `now=build/litebird`,
  `built-ins language annexB`, 47,967 tests, 830 skipped): the pass sets are
  identical both ways — **37,827 pass, 0 pass in now and not in before, 0
  pass in before and not in now**, the runner's own exit criterion. One case
  moved from `timeout` to `fail` between the two phases; the `before` phase
  ran while other checks used this box, both states are not-pass, and the
  case is one of the 10,131 the engine fails anyway.

## 5. What is still open

- **Matching Node is still a redesign.** 3,525 B against 761: the units of a
  level have to shrink by 4.6×, which is the tree-walker recursing once per
  expression and belongs to the bytecode VM row or to `evaluate`'s reshape —
  the row says so and still says so.
- The ceiling still stops paying near 4,750, where `kMaxCallDepth`'s
  ~20,000-guard increments appear, and running the interpreter's recursion on
  a thread with a larger stack (the row's way 2) is untried: a host decision,
  not a frame fix.
- `eval_call`'s 592 B is now the largest hot frame; its size is not explained
  by any one local (the not-a-function extraction moved nothing), so the next
  cheap byte there is unproven.
