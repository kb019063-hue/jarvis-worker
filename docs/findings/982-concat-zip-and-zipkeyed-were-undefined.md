# `concat`, `zip` and `zipKeyed` were `undefined`

**Finding 982, Phase 982.** The joint-iteration statics did not exist here
at all: `Iterator.concat`, `Iterator.zip` and `Iterator.zipKeyed` were all
`undefined`, and 118 test262 tests failed for their absence — `X is not a
function`, missing property descriptors, missing `length`. Chromium 158 has
all three, and Node v22.22.3 has none of them, so the oracle for every
behavior below was Chromium, probed through `tools/watch/chrome.sh`, with
the tests' own `info` blocks as the spec text.

The shape that matters is the asymmetry between the three. `concat` is
lazy twice over: each argument's `@@iterator` method is read once at call
time but never called until its source's turn comes, and a done source is
simply left behind, never closed. `zip` and `zipKeyed` are eager: options
first (`mode`, then `padding` only for longest), then the outer iterator is
opened and consumed to exhaustion — or the key list snapshotted and each
key's value flattened — before the helper is even returned, with every
already-opened inner closed in reverse on the way out if anything throws.
And `return()` before the first `next()` completes the helper *first* and
then closes, so a reentrant call from the close answers done, while a
`return()` after a yield runs the close under `executing` and the same
reentrant call throws — the suspended-start and suspended-yield tests pin
both halves, and the older helper kinds keep their old state machine
because no test of theirs distinguishes.

What the fix pointedly does not touch is everything the engine underneath
cannot say yet: fourteen of the remaining failures are files that mention a
`123n` BigInt literal and never parse, and five need a `Proxy` the engine
does not have. Those fail identically before and after — the phase's +99/−0
is everything the feature itself can move.
