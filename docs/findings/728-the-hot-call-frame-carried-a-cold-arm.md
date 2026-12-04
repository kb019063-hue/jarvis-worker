# Finding 728 — the hot call frame carried the `super` arm's strings

Status: **mostly resolved**: the largest of the ten frames is smaller and the
recursion ceiling moved; the cost as a whole is still 5× Node's. Phase 728,
`docs/phases/728-a-js-call-reaches-node-depth.md`.

## The finding

`JsInterpreter::eval_call` was 696 bytes of native stack — the largest single
frame in a JavaScript call level, and every ordinary `f()`, `o.m()` and
`o[k]()` pays it, because a C++ frame's size is chosen once for the whole
function and not per branch. The branch that set it was `case
NodeKind::SuperMember`, which declares a `JsValue key_val`, a `JsValue base`
and a `std::string message`, and concatenates that message three ways to
build *"Cannot read properties of undefined (reading 'x')"*. No plain call
executes a line of it.

The cost of the whole level was measured in Phase 705 at 4,055 bytes against
Node v22.22.3's 761, capping `function d(n){ return n === 0 ? 0 : 1 + d(n-1); }`
at 1,838 levels where Node reaches 9,636.

## Why nothing noticed

Nothing counted bytes. The row that calls a JavaScript call "slow" measured
*time* (`tools/bench/bench_js_core.py`: a call costs ~2.4 µs), and time and
stack are different costs — a frame can be fat and still fast. It took a
bisected depth ceiling and an instrumented stack pointer to see it, which is
what Phase 705 added (`tools/conformance/measure_js_call_frame.py`).

## The rule it breaks

None of the language's. This is an engineering cost: V8 gives a JavaScript
frame ~761 bytes and we gave it 4,055, so a program that Node runs to 9,636
levels the engine stopped at 1,838 and `functions.dat`'s `deep recursion` case
failed. The standard only requires that a runaway recursion raise a catchable
`RangeError`, which it did and does.

## The fix

Phase 728, section 2: `super.m()`'s callee resolution moved to its own
`JsInterpreter::eval_super_member_callee`, taking the two `JsValue`s and the
`std::string` out of the frame every call level pays for. `eval_call` 696 →
536 B; the ceiling 1,838 → 1,914.

## What it still costs

Matching Node would need the ten units of a level to average 76 B. The next
cheap step is folding `combine_binary` (104 B) into `eval_binary` (96 B) for
the short-chain path, which is worth about 100 levels by the same arithmetic;
the rest is the tree-walker's shape, not its frames.
