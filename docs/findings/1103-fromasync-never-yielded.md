# `fromAsync` never yielded

**Finding 1103, Phase 1103.** `Array.fromAsync` awaited with a wait
that never yields: its `await_value` spun the event loop until the
promise settled, and for an already-settled promise that returns at
once — so the whole walk, all `next()` calls and element reads and
mapper calls, ran inside the `fromAsync()` call itself. A script that
mutated the source after the call mutated nothing the walk would
read: `items.push(4)` after `Array.fromAsync(items)` answered
`[1,2,3]`, and 4 test262 tests failed for the missing laziness.

The shape that matters is where the call ends: after the first
`next()`, not after the last. Node answers `@@iterator`, `next#0`,
*return*, `next#1`, *settled* — the acquisition, the result's
construction, and one step run in the prefix, and every step after
that is a microtask. For an array-like the length and the first
element are the prefix. So the walk is now one continuation held in a
shared walk state: each step subscribes to the promise it answered
with `Promise::subscribe`, whose reaction runs as a microtask even
when the promise is already settled — exactly what Await does. The
close sites, the un-awaited yielded values, and every rejection the
prefix already produced are byte for byte what they were; only the
scheduling moved.
