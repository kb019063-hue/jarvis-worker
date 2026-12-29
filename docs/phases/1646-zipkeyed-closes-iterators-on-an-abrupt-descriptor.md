# Phase 1646: zipKeyed closes its iterators on an abrupt descriptor

([finding 1646](../findings/1646-zipkeyed-left-its-iterators-open.md))

## What was wrong

`Iterator.zipKeyed` opens one iterator per key of its `iterables`
argument, eagerly. §27.1.2 step 12 then visits the remaining keys,
reads each key's descriptor with `iterables.[[GetOwnProperty]](key)`,
and puts IfAbruptCloseIterators on every abrupt step of that loop —
the descriptor read included. In `src/js/BuiltinsIterator.cpp` the
enumerability re-examination (`joint_key_enumerable_now`) ran outside
the close-on-abrupt guard the value read and the iterator opening
already had, so when the descriptor read threw — a Proxy whose
`getOwnPropertyDescriptor` trap throws on a later key — the error
propagated and the iterators already opened were never closed: no
`return` ran, in any order. Measured on the claim base (`6a524ddb`)
with a Proxy of `{first, second, third}` whose trap throws
`RangeError` on `"third"`: the caller sees the RangeError (correct)
and the close log is empty (wrong — it should read
`["close second", "close first"]`, with the first iterator's own
throwing `return` swallowed against the pending error). The pinned
test262 file
`built-ins/Iterator/zipKeyed/iterables-iteration-get-own-property-abrupt-completion.js`
fails on exactly that log; the directory stood at 81/82.

## The fix

The descriptor-step peek gets the same abrupt guard its neighbours
already carry: the enumerability check runs under a catch that — for
anything but an internal unwind — closes the opened iterators in
reverse order with a throw completion pending
(`close_joints_throw`, §7.4.11 step 5) and rethrows the original. The
peek itself is unchanged: it still reads the live property table (or
the exotic's computed answer, which is what runs a Proxy's trap),
honouring mid-iteration attribute flips and deletions, as the
surrounding comments describe. One guarded call in the eager-opening
loop of `Iterator.zipKeyed` (`src/js/BuiltinsIterator.cpp`); no other
step's behaviour changes.

## Evidence

- Suite `1646-zipkeyed-closes-iterators-when-a-descriptor-read-throws.cpp`
  pins the mechanism (close order, the swallowed close failure, the
  original error's identity), the first-key case (nothing opened,
  nothing closed), and the neighbouring abrupt steps (value read,
  iterator opening) as controls. Red on the base, green here.
- test262 at the pinned corpus: `built-ins/Iterator/zipKeyed` + `zip`
  81/82 → **82/82**; the whole `built-ins/Iterator` directory
  **684/684**. Differential against the base binary over that
  directory: 1 gained, 0 lost.
- `make test`: all **1404 engine suites + 114 cross-origin checks**
  pass, taken in two stretches cut at the iframe depth-cap suite
  (1258 + 146) because a single-process run in this two-core sandbox
  aborts on timing-sensitive tests under load, as the base tree does
  at a different one (measured there; each stretch green, and that
  suite green alone and at its stretch's head).

## Still open

Nothing of this step. The descriptor read remains a table peek rather
than a literal `[[GetOwnProperty]]` internal-method call; where the
two could diverge (an exotic receiver whose computed-property answer
is not its descriptor's enumerability) no test in the pinned corpus
disagrees, and the peek's trap behaviour is what the abrupt path
above now guards.
