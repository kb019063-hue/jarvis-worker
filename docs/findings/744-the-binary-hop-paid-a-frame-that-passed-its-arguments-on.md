# Finding 744 — the hot path paid a frame whose whole job was to pass its arguments on

Status: **resolved for the frames it names**: the binary hop is one frame,
the `arguments` object and `import()` live where only their users pay for
them, and the recursion ceiling moved 1,914 → 2,081. The cost of a level as a
whole is still 4.6× Node's. Phase 744,
`docs/phases/744-a-recursion-level-pays-one-binary-frame.md`.

## The finding

`JsInterpreter::eval_binary` was a frame with one tail call in it: test
`left_chain >= 8`, then `return combine_binary(expr, evaluate(expr->left,
env), env)`. It kept no state, made no decision the arm calling it could not
make, and sat on the path every JavaScript recursion level crosses —
`1 + d(n - 1)` nests it once per level. A C++ frame's size is chosen once for
the whole function, so the pass-through cost every arithmetic level, and the
row that measured the level's cost (705) counted it in the 144 B that, with
`combine_binary`'s 160 B, made the `+` of a recursion the second most
expensive hop after `eval_call`.

The same shape, one level down: `invoke_function`'s frame carried the
§10.4.4 `arguments` block's locals — the parameter-name vector and the
`MappedArguments` pointer — that only a function whose body reads
`arguments` needs, and `evaluate`'s carried the `import()` arm's message
string and promise machinery that no ordinary expression executes. That is
the fault Phase 728 named in `eval_call` and fixed for its `super.m()` arm;
it had two more instances and a pure pass-through left.

## Why nothing noticed

`-fstack-usage` was not part of anyone's loop, and the pass-through frame
does not even look like a cost: it is one line of code, and readers see the
tail call, not the frame. Phase 705's probe
(`tools/conformance/measure_js_call_frame.py`) measures the whole level, so a
per-frame waste hides inside a number that is "just what a level costs" until
someone asks the `-O2` frame sizes per function and compares them with what
each function's branches actually declare.

## The rule it breaks

None of the language's. The binary operators answered the same values in the
same order before and after; `arguments` and `import()` observably identical.
It is the same engineering cost Phase 728 recorded: the depth a script may
recurse is native bytes per level, and frames that special cases pay for are
levied on every level.

## The fix

Phase 744, section 2: the chain test moved into `evaluate`'s `Binary` arm,
which tail-calls `combine_binary` directly (long chains keep the iterative
`eval_binary_chain`), and `eval_binary` is deleted; the `arguments` block is
`make_arguments_object`, the `import()` arm is `eval_import_call`, and the
not-a-function refusal is `throw_not_a_function`. Measured on this host:
3,830 → **3,525** bytes per level, ceiling 1,914 → **2,081**, `recursion`
bench 1.20× faster on a repeated batch, and `functions.dat: deep recursion`
passes — the corpus case `d(2000)` is `2000` where Phase 705 recorded a
`RangeError`.

## What it still costs

3,525 B against Node's 761, and the accounted frames sum to ~2,500 of it —
the rest is the `prepare` lambda, guards, scopes and alignment. The next
byte is not obviously anywhere: `eval_call`'s 592 B resists a first
extraction, and the level's shape itself (a native recursion per expression)
is the redesign the row defers to the bytecode VM.
