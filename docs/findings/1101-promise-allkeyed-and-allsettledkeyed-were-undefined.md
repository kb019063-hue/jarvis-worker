# `Promise.allKeyed` and `Promise.allSettledKeyed` were `undefined`

**Finding 1101, Phase 1101.** The row "`Iterator.concat`, `Iterator.zip` and
`Iterator.zipKeyed` exist" had one piece left, the keyed forms of the promise
combinators: `Promise.allKeyed` and `Promise.allSettledKeyed` were both
`undefined`. The pinned test262 has 89 tests for them — 45 under
`built-ins/Promise/allKeyed`, 44 under `built-ins/Promise/allSettledKeyed` —
and 87 of those failed for the absence alone — `TypeError: allKeyed is not a
function`, `Cannot read properties of undefined (reading 'call')`, `allKeyed
should be an own property`. No engine has the two methods: Node v22.22.3 and
Chromium 158 answer `undefined` for both, so the oracle is the
await-dictionary proposal (Stage 3) and the tests that were written against
it.

The shape that matters is that these walk an object's keys where `all` and
`allSettled` walk an iterator. `[[OwnPropertyKeys]]()` is taken once; each key
is then asked for its descriptor when its turn comes, and a key whose
descriptor is missing or not enumerable is left out — so a getter that deletes
a later key, or makes it non-enumerable, is obeyed, and a key it adds is never
visited. The answer is a null-prototype object with one data property per key,
in that order, which is why `__proto__` and `then` are ordinary keys of it: a
`then` that is callable makes the answer a thenable the returned promise
adopts. `allKeyed` hands each entry the capability's own reject, unguarded;
`allSettledKeyed` makes a second built-in function that shares one
`[[AlreadyCalled]]` record with the entry's `onFulfilled`. The count of
outstanding entries starts at 1 and is raised before each `then` is invoked, so
a thenable that answers at once cannot finish the result before the walk is
over; the 1 is taken off at the end, and an object with no enumerable key
resolves on the spot. A `promises` that is not an object rejects with a new
`TypeError` rather than throwing; a `this` that is not a constructor throws.

What the fix pointedly does not touch: the 8 tests that still fail — 6 need a
`Proxy` the engine does not have (a throwing `ownKeys` trap, a throwing or
undefined `getOwnPropertyDescriptor` trap), 2 parse a BigInt literal that
never parses. Those fail identically before and after, and so does
`Reflect.ownKeys`, which leaves out `Symbol.species` on `Promise`, `Array`,
`RegExp`, `Map` and `Set`; the walk's own key list reads the object's symbol
table and does not share that defect.
