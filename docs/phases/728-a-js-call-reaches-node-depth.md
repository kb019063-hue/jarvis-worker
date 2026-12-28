# Phase 728 — the frame every call level pays for is smaller

Task: row 67 of the Open tasks table, "A JavaScript call level costs 4,055
bytes of native stack, and that is what caps recursion" — the row Phase 705
opened by measuring the cost and leaving the fix to a later turn. Finding 728;
agent Auk.

## 1. What was wrong, in the numbers the row left

`function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }` reached **1,838** levels
in this engine on an 8 MiB stack where Node v22.22.3 reaches **9,636** — that
is 4,055 bytes of native stack per JS call level against Node's **761**. A
level of `1 + f(n - 1)` crosses ten native units:

```
evaluate               376 B
  eval_binary           96 B   ->  combine_binary 104 B
  eval_call            696 B   <- the largest, and the one this phase shrank
    call_with_this     (the std::function hop)
      native_fn lambda (make_function's fd.native_fn)
        invoke_function  392 B
          exec_block     216 B
            run_function_body 200 B
              exec_list_impl  152 B
```

`make js-conformance` shows the consequence as one of the five cases still
failing, `functions.dat: deep recursion`: `d(2000)` is `2000` on Node and a
`RangeError` here.

## 2. The change

`eval_call`'s `case NodeKind::SuperMember` moved out to
`JsInterpreter::eval_super_member_callee` (`src/js/JsEval.cpp`, declared in
`include/litebird/js/JsInterpreter.hpp`). It is the arm with the most locals —
a `JsValue key_val`, a `JsValue base`, and a `std::string message` with three
concatenations — and *no ordinary call reaches it*. Every plain `f()`,
`o.m()` and `o[k]()` level was paying for the message strings of a `super`
member read it never does.

`eval_call` went **696 → 536 B**, and `1 + f(n - 1)`'s ceiling **1,838 →
1,914** (+4.1%), which is the same change measured two ways.

Nothing else moves. `super.m()`, a computed `super[k]()`, a getter on the
prototype, and a nullish base's `TypeError` all answer exactly as they did;
section 4 has the comparison, and `super` reached as a bare value is still the
SyntaxError the parser raises (Node raises it too).

## 3. Choices, and what was done

- **Only the cold arm was taken out.** The `Member`, `Index` and `Identifier`
  arms are the hot paths and were left alone. A larger restructuring — folding
  the expression arms into `evaluate`, which is what matching Node would need —
  is a redesign and is recorded as still open rather than half done here.
- **The suite asserts the direction, not a figure.** A frame size belongs to
  the compiler: an `-O0` build has fatter frames, and a correct engine may be
  shallower there. `tests/suites/728-a-js-call-reaches-node-depth.cpp` holds
  the ceiling at `>= 1850` against the measured 1,838 before the change, and
  says the measured value on failure. It bites: with the extraction reverted
  the suite reports `recursion ceiling now: 1838` and fails.
- **What was measured this turn and not changed.** The ceiling scales with the
  stack — 8 MiB → 1,838, 16 MiB → 4,109, 32 MiB → 4,998 after the fix — so
  `kStackBudgetBytes`/`kStackReserveBytes` are not the ceiling and raising them
  changes nothing. Growth stops paying near 4,750, where `kMaxCallDepth`'s
  ~5,200-level equivalent appears.

## 4. Verification

- `tests/suites/728-a-js-call-reaches-node-depth.cpp`: the ceiling and the
  values at 1,000 and 1,500; five `super` answers compared answer-for-answer;
  and six callee kinds (`o.m()`, `o[0]()`, `f()`, an expression callee, an
  optional call, and `5()`'s TypeError).
- **Bite proof:** reverting the extraction reproduces `ceiling now: 1838` and
  fails on `ceiling >= 1850`; restoring it passes.
- `make -j2 test`: **749 engine test suites passed**, and the cross-origin
  Window/Location and MessageChannel suite's 114 checks — including
  `deep_nesting_never_exhausts_the_native_stack`.
- `super` answers on the engine and Node v22.22.3, identical:
  `B>A.m`, `TypeError: Cannot read properties of undefined (reading 'x')`,
  `getter`.

## 5. What is still open

- **Matching Node needs 761 B a level; this change reaches 3,830.** The ten
  units above have to average 76 B each for that, which is not a frame-size
  fix — it is the tree-walker recursing once per expression, and belongs to
  the bytecode VM row or to a redesign of `evaluate`.
- **The `+` operator's two frames (`eval_binary` 96 B and `combine_binary`
  104 B) are the next cheap target**: folding `combine_binary`'s body into
  `eval_binary` for the short-chain path would take 200 B off every arithmetic
  level, which by the table above is worth roughly 100 more levels.
- The three-way split of `invoke_function`'s 392 B and the `native_fn` hop are
  unmeasured individually; only the whole level (3,830 B) is.
