# `chunks` and `windows` were `undefined`

**Finding 1013, Phase 1013.** `Iterator.prototype.chunks` and
`Iterator.prototype.windows` did not exist here at all: both were
`undefined`, and 73 test262 tests failed for their absence — `X is not a
function`, missing property descriptors, missing `length`. There is no
engine oracle for either — Chromium 158 answers `undefined` for both names,
and so does Node v22.22.3 — so every behavior below was read off the
iterator-chunking proposal's spec text (`tc39/proposal-iterator-chunking`,
Stage 4) and the tests' own `info` blocks.

The shape that matters is what the two share and where they split. Both
are ordinary lazy iterator helpers: the size is an integral Number in
1..2^32-1 with no coercion, every validation failure closes the underlying
iterator before it throws, `next` is read once and only after the arguments
check out, a step abrupt completes without closing, and natural exhaustion
never calls `return`. Then `chunks` drains its buffer into each yield —
the tail flushes short — while `windows` slides its buffer under fresh
copies, and the undersized mode decides the one case the tests crowd
around: `"only-full"` (the default) yields nothing for a run that never
fills, `"allow-partial"` yields it once. The spec text settles the one
question no test asks, whether a trailing partial follows full windows
(it does not: only a buffer smaller than the window yields), and the
implementation follows the text there rather than the tests.

What the fix pointedly does not touch is everything around the pair: the
remaining `built-ins/Iterator` failures are other methods' — `includes`,
`join`, `Symbol.dispose` — and fail identically before and after. The
phase's +73/−0 is everything this feature can move.
