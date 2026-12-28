# Finding 1520: the canvas check was the gauntlet

## The mechanism

Every `set_property` began by asking whether the value being written to is a
canvas context: `canvas_context()` — an out-of-line read through the value's
extra block into a `std::variant`, returning a reference to a
function-local `static const std::shared_ptr` whose very existence costs a
thread-safe-initialization guard load per call — and, on some answers, a
second call and a `dom::slot` lookup. For an ordinary JavaScript object the
answer was always "no", and the write paid for the question anyway, on every
assignment the engine ever made.

The phase's unsound bound (the whole exotic gauntlet — canvas check,
primitive refusal, `__proto__` compare, exotic `set` switch, assign hook,
wrapped-string guard — removed at once) priced all of it at **1.04–1.05× of
the `property` case** and nothing measurable on `loop`/`call`/`array`.
Removing the canvas check alone reproduced that bound exactly: the other
five checks together are indistinguishable from zero on this host. The
exotic branch the task row suspected was, in full, one canvas check.

The fix is not a removal — the check is load-bearing (the engine's own
`1043-offscreen-restores-its-paint` fails when the head never consults the
canvas path, because save/restore writes paint objects through it, shapes
the prototype accessors do not cover) — but a **short-circuit**: the value's
extra block, read inline (`m_extra`), fronts the block. A canvas context
lives only in an extra block, so the guarded code runs exactly when it ran
before, and ordinary writes — objects, arrays, strings-as-values, functions
whose extra is their function payload that is not a canvas — skip the two
calls and the static's guard. The sound version keeps half the bound
(`property` 1.01–1.02× over four runs); the other half is the inline
null-check itself, which is the price of keeping the check's semantics
rather than deleting them.

## What a suite can and cannot see

The guard is unobservable by construction — that is its point — and the
suite (`1520-a-canvas-write-guard-changes-no-answer`) pins the contract
around it rather than the guard itself: both canvas shapes (HTML accessor
path, offscreen legacy path) answer as before, an author's own property
shadows the native state, functions and plain objects write plainly, and
the head's neighbours (wrapped-string indices, `__proto__`, array length,
primitives) are unmoved. The instructive mutation ran the other way: a
mutant that *disables* the canvas path passes my suite outright — every
shape my suite writes routes through accessors or the exotic — and is
killed only by `1043`, which is where the head check's real work lives.
Both facts are recorded: a suite pins what its shapes exercise, and the
corpus as a whole is the reviewer.

## Why this closes ③

The row's suspicion — that `set_property`'s exotic machinery taxes writes
that never use it — is now priced: the machinery's cost was one canvas
check, it is now one inline null-check on values that carry an extra block
and no cost at all on values that do not, the whole-write-path bound was
4–5% of the property case and nothing else, and the sound share of that is
1.01–1.02× — at the noise floor, recorded for its own sake. What remains
on the row is ④ and the bytecode VM.

## Files

`src/js/JsValue.cpp`, `tests/suites/1520-a-canvas-write-guard-changes-no-answer.cpp`
