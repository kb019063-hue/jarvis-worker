# 1254. The host's half of the suite was missing, so the engine was charged for it

`tools/conformance/run_test262.py`, mended by
[phase 1254](../phases/1254-the-262-the-engine-can-answer.md).

## What was wrong

test262 has two halves. One is the language, which the engine under test
answers. The other is the host, which the *runner* answers, through one global
object called `$262`: the global object itself, a second realm, a detached
buffer, a collection, an agent. The runner answered none of it — the docstring
said as much in a single line — and a test that so much as mentions `$262`
therefore failed, in a reading whose headline number is a count of engine
failures.

**Two of the 498 tests in the suite that name `$262` passed.** The other 496
were counted against the engine for a reason the engine could not have
answered: `$262.createRealm is not a function`, `$262 is not defined`. The
detached-buffer family is the clearest case — `built-ins/Uint8Array/prototype/
toBase64/detached-buffer.js` and its kin across `TypedArray`, `DataView`,
`ArrayBuffer` and `TypedArrayConstructors` — because the engine has been able
to detach a buffer since Phase 157 and has been failing the tests that check
what a detached buffer does for as long as the runner has existed.

## What it cost, and what it was worth

Measured with one binary and two runners, per test:

```
the 498 tests that name $262      2 -> 140      +138, 0 lost
the default 21 directories       15,453 -> 15,484   +31, 0 lost  (of 15,686)
built-ins language annexB        39,185 -> 39,463   +278, 0 lost (of 47,967)
```

The whole-suite lane's `skip` went 8 → 9 on the first attempt and back to 8 on
the second, and that is the finding's own lesson, below.

## The three things worth keeping

**A line in a docstring is not a measurement.** "`$262` is not provided, so
tests that need it fail" was true, readable and read by nobody: it does not say
how many, and a failure with a known cause reads like a failure that is
somebody's. It was 496 tests, 278 of them in the lane whose figure the ledger
publishes. The sentence was cheap to write and cost a year of a number being
wrong in a direction nobody had reason to check.

**A host object is only honest if the engine really does the thing.** Four
members were obvious (`globalThis`, indirect `eval`, `transfer()` for
detachment, the shell's `gc`). The fifth, `createRealm`, is the one worth
having — 268 of the 498 ask for it — and it is only honest because a frame's
`contentWindow` **is** a realm here: `!== window`, its `Array !== Array`, an
array made inside it is not `instanceof` this realm's `Array`, and two frames
differ from each other. Without that check it would have been a wrapper that
returns `globalThis` and turns 268 failures into 268 passing tests that prove
nothing. `agent` and `IsHTMLDDA` are not given for the same reason: the engine
has no `Atomics` and no host-defined `[[IsHTMLDDA]]`.

**The cost of a harness is per test, and the argument limit is a grade.**
Giving `$262` to every script added ~700 bytes to each of 47,967 command lines;
`language/identifiers/start-unicode-10.0.0-escaped.js` was passing at the
kernel's limit and became a `skip` — the runner's `skip`, the one status that
says "this test was not graded". A per-test diff found it, and nothing else
would have: the totals still rose by 277. The object now goes only to the tests
that name it, or whose included harness does.

## What a second realm exposed on the first day

Ten tests that had been failing as "`createRealm` is not a function" now fail
on the engine's own answer, and two of them are defects the tree did not know
about:

- **The six `annexB/built-ins/RegExp/legacy-accessors/*/this-cross-realm-
  constructor.js`** — 0 of 6. B.2.5.2's getters must throw a `TypeError` for a
  receiver that is not this realm's `%RegExp%`; a `RegExp` constructor from a
  second realm is accepted. It is a row of its own
  ([task](../tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md)).
- **`built-ins/AggregateError/proto-from-ctor-realm.js`** — with a cross-realm
  `newTarget` whose `prototype` is `null`, a primitive or a Symbol, the object
  takes this realm's `%AggregateError.prototype%` instead of that realm's.
  `undefined` is right, so it is the `not an object` branch of the same rule.
  Row 40's file now says so.

Both were unreachable before, and both are cheap next to the 268 that
`createRealm` opened.
