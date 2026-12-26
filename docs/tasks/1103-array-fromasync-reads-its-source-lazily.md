# `Array.fromAsync` reads its source lazily

`Array.fromAsync` runs its whole walk inside the call: every `next()`,
every element read, every mapper call happens before the method
returns, so a mutation after the call is never seen and 4 test262
tests fail (`built-ins/Array/fromAsync/asyncitems-array-{add,
add-to-singleton,mutate,remove}.js`).

The rule, probed in Node v22.22.3: the call runs only the synchronous
prefix — the iterator acquisition, the result's construction, and the
first `next()` call — and every step after that runs on the microtask
queue, once the caller has had its turn. For an array-like the first
element is read with the length, and the rest after the return; the
mapper runs after the return too, even for the first element. Every
abrupt prefix step (a throwing method getter, a `next()` that throws,
a non-object iterator, a non-callable `next`, a throwing `length` or
first element, a non-callable mapper) rejects the promise — none
throws out of the call.

What is *not* part of it: the values are already right and stay as
they are. `fromAsync` itself never awaits a yielded value — a promise
from an async iterator passes through raw, `settled: [{},2]` — and
the sync path's awaiting belongs to the async-from-sync wrapper,
which keeps it. The close sites (§7.4.16 at the mapper's call, the
mapper-result await, the property definition, and the k guard, never
at the source-step `?` operations) are unchanged; Node closes more
than the spec there, and the spec's sites stand (Phase 441).
All of it lives in the `fromAsync` installer in
`src/js/BuiltinsArray.cpp`: the blocking walk becomes one
continuation driven by `Promise::subscribe`, which is the Await —
its reaction runs as a microtask even when the promise is already
settled.

## Files

`src/js/BuiltinsArray.cpp` (the `fromAsync` installer),
`tests/suites/1103-*.cpp`

## Described in

ECMA-262 §23.1.3.1 (`Array.fromAsync`); test262
`built-ins/Array/fromAsync/asyncitems-array-*.js`;
`tools/conformance/run_test262.py`; Node v22.22.3

## Checked on `main` at `e310ba6` (Phase 1187)

The four cases this row names pass, and the walk is on the microtask queue:
`python3 tools/conformance/run_test262.py` over
`built-ins/Array/fromAsync/asyncitems-array-{add,add-to-singleton,mutate,remove}.js`
answers **4 tests run, 4 pass**, and `var a=[1]; var p=Array.fromAsync(a);
a.push(2)` answers `1,2`. The 17 failures of the whole directory are BigInt
literals in the harness and ~~one test that needs `Proxy`, which are other
rows'~~ **its proxy case — `this-constructor-operations` — is a species/realm
question, not the Proxy's absence any more: the Proxy answers for every
internal method since Phase 1323**
([phase](../phases/1323-proxy-traps-answer-for-every-internal-method.md),
[finding](../findings/1323-proxy-traps-answer-for-every-internal-method.md))
**and Phase 1416 routes the built-ins through its traps**
([phase](../phases/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md),
[finding](../findings/1416-the-proxy-follow-through-the-built-ins-answer-through-the-traps.md)).
[Phase 1187](../phases/1187-the-rows-that-were-already-done.md),
[finding 1187](../findings/1187-the-board-offered-finished-work.md).

**Struck in Phase 1187:** this pull request strikes the row's title through and leaves the file as it is here.
