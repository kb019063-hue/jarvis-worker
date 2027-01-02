# Phase 1708 — a proper tail call does not grow the stack

`return f(n - 1)` re-entered the interpreter: `exec_return_stmt` evaluated the return's call
expression through the ordinary call paths, so a tail-recursive chain grew the native stack one
activation per level (Phase 901's own measurement, 208 bytes a level) and died at
`kMaxCallDepth = 20000`. ECMA-262 §10.2.3, through §14.6.2's tail positions, makes such a call a
proper tail call that reuses the running frame: `f(1,000,000)` completes on Node v22.22.3 and
threw `RangeError` here.

## Change

`src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`.

Recognition (`classify_tail_callee`, `tail_call_shape`): a `return` whose expression is a call —
an identifier callee, a member callee, a nested call whose result is the function
(`getF()\`${n-1}\``, `o.f\`${n-1}\``) or a tagged template — and whose statement the body can
unwind (`frame.tail_allowed`). The recognition is shallow on purpose: an optional chain, `eval`,
`super` and a bare `return f;` keep the ordinary path, which is today's recursion and is correct.

Staging (`exec_tail_return_stmt`, `noinline`): the callee, its receiver and its arguments are
evaluated into locals, and the call is published into the thread-local pending-sync-call slot —
the same publish the fast paths make — only after everything is evaluated. Evaluating a tail call's
own arguments can run a nested call (`return target(...args.map(f))`), and a nested call stages
itself into that slot: a tail call staged early would be overwritten mid-flight (the WebAssembly
specification's runner calls every export through one, and 9,402 of its commands came back
`undefined` before the staging moved last). A member call passes its base (sloppy boxing as the
fast paths do; verified against Node: sloppy boxes, strict passes the holder), everything else
passes `undefined`; a tagged template passes the template object first, the substitutions after
(§13.2.8). When the callee is a script function the trampoline can unwind (not native, async, or a
generator; a closure this heap made), the return answers `Flow::TailCall`; anything else runs the
ordinary way, as the return's value.

Unwinding (`run_single_return_body`, `drive_trampoline`, both `noinline`): the body loop rebinds
the recorded callee's node, environment, receiver and arguments into the running frame and runs the
body again, while the body keeps recording tails; the first `Return` — its value, or a frame's own
non-tail return (`Frame.returned`) — ends the chain. The loop owns each iteration's slot contents
(a body can stage nested calls into the same thread-local slot) and releases the iteration's
environment the moment the tail unwinds, which is what keeps a 100,000-deep chain at one live
environment at a time. Both helpers are `noinline` so their frames are paid only by a chain that
actually takes tail calls: `exec_return_stmt` stays 48 bytes and a single-return body that cannot
tail keeps the frameless evaluation of Phase 901.

`exec_try` keeps §14.16's tail positions: the guarded Block's statements are never in tail
position — under a catch, the call has to happen inside the arm's own protection (the trampoline
would run it after the try block's native scope is gone, and a throw from the tail callee would
escape the handler); the catch arm itself is in tail position when no finalizer will settle the
completion, and a try with a finalizer keeps every arm ordinary (§14.15). A for-in/of body is not
in tail position either (§14.6.2): when it returns, the iterator's close runs between the call's
completion and the return's, so `exec_for_each` disarms the flag around the body.

The suites that pinned an overflow through a tail-recursive chain
(`tests/suites/836-recycled-call-frames-and-direct-dispatch.cpp`,
`tests/suites/1206-kept-frames-keep-their-names.cpp`) now recurse through an ordinary
(`var t = inf(n + 1); return t;`) chain: what they pin is the bounds of the ordinary evaluation,
and a proper tail call runs to completion by design.

## Measurement

`build/litebird --run-js 'function f(n) { if (n === 0) return "bottom"; return f(n - 1); }
console.log(f(1000000));'` prints `bottom` on this tree; the tree at `ffb8c8f10` throws
`RangeError` at the 20,000-level cap. The ordinary recursion's depth ceiling moved from ~19,975 to
~16,915 levels on the same 8 MiB stack — the trade is `enter_pending_sync_call_into` staging the
shared slot (384 bytes vs 160), and 16,915 is still above Node v22.22.3's 15,656 warmed ceiling on
the same host.

The graded set (`python3 tools/conformance/run_test262.py --binary
before=/tmp/lb-before-1708/build/litebird --binary now=build/litebird`, before = `ffb8c8f10`):
15,686 tests run, before 15,669 pass [fail 17], now 15,671 pass [fail 15] — 2 gained
(`tco-call.js`, `tco-member.js`, the tagged-template shapes of the graded set), 0 lost.

## Suite

`tests/suites/1708-a-proper-tail-call-does-not-grow-the-stack.cpp`: fifteen checks, each walking
100,000 levels — the depth itself and the value that crosses the reused frames; identifier, member,
nested-call and tagged-template callee shapes; the arguments mapping of a tagged tail call; the
receiver rules (strict callee sees the holder, sloppy sees its box); `arguments` through a tagged
tail call; a try's guarded block keeping its nesting and its catch (1,000 levels, not 100,000);
the catch arm unwinding; a finalizer running once per level around a non-tail recursive return;
and the exclusions (a bare `return f;`, an optional chain, `return eval(...)`).

## Not in this phase

- Tail positions in loops (§14.7.4.3): `while (true) return f();` as the loop's continuation. The
  graded set's loop-shaped `tco.js` still fails; the trampoline unwinds returns only.
- Tail calls out of a generator or an async function: the gate excludes them, so they keep the
  ordinary evaluation.
- The corpus case `deep-nesting.dat: stack overflow inside a promise callback rejects the promise`
  was rewritten in this phase: its `return down()` is a proper tail call now — an infinite one, per
  the specification, where Node (no proper tail calls) overflows. The case recurses through an
  ordinary chain and pins the same behaviour on both engines.

## Verification

Run on this checkout after the change:

- `make -j2 build/test_suite`, then `./build/test_suite`: 972 PASSED through the abort at suite
  906's timing assertion (below); every suite on the changed paths passed —
  `a_proper_tail_call_does_not_grow_the_stack`, `tail_call_js_eval_and_sync_call_frames`,
  `recycled_call_frames_and_direct_dispatch_preserve_semantics`,
  `kept_frames_keep_their_names_and_stack_bounds`,
  `an_init_event_converts_every_argument_before_it_sets_one`,
  `html_restore_keeps_paint_and_shadows`. On the tree with `origin/main` merged (the pushed head),
  1023 PASSED through the same abort — main's new suites all pass with this change in.
- Suite 906's timing assertion (`getcomputedstyle_with_many_container_rules`, 209–241 ms against a
  200 ms budget in a whole run) fails the same way on the unmodified tree at `ffb8c8f10`
  (205.8 ms, 971 PASSED) in this sandbox, and passes in isolation on both (31 ms): a whole-run
  timing flake of this two-CPU sandbox, not this phase. The before tree's 971 plus this phase's own
  suite are the 972.
- `python3 tools/conformance/run_test262.py --binary before=/tmp/lb-before-1708/build/litebird
  --binary now=build/litebird`: 15,671 vs 15,669, 2 gained, 0 lost — the same on this phase's tree
  and on the merged head.
- `make js-conformance`: 1203/1203 (100%), 0 crashes, 0 timeouts on the merged head. On this
  phase's own tree it was 1202/1203: the corpus's one steady failure (`iteration.dat`, no property
  named `Symbol.iterator`) was fixed by a landing this merge takes; the corpus's stack-overflow
  case (`deep-nesting.dat`) was rewritten here and passes on both.
- `make dom-conformance`: 678/678 (100%), 0 crashes, 0 timeouts.
- `make wasm-conformance`: 27,392/27,400 commands of the WebAssembly specification's own scripts
  (core and tail-call), 0 fail — the exports' runner is a tail-call client, and this is the check
  that found the staging order.
- `python3 tools/ci/check_docs.py --base origin/main` and `python3 tools/ci/check_suites.py`: see
  the pull request.

Not run here: `make test`'s whole run (this sandbox aborts a worker test on its fixed four-second
`wait_for` budget under load; the same suites passed one by one above) and the AddressSanitizer
suite (a cold sanitizer build has run out of memory in this sandbox before). CI's jobs on the
pushed head are where they run.
