# Finding 716 — the key list was a snapshot, and so was the answer

**Severity:** a wrong answer from a valid program, and one that names its own
cause in the output: `Object.entries` reported `[["c", null]]` for a property
that a getter had already deleted. The `null` is the read of a property that no
longer existed.

**Found by:** a fresh full test262 run on `main` (`17572e92`, Phase 706 landed):
15,686 tests, 15,419 pass, 267 fail. Bucketing the 267 by directory showed
`built-ins/Object/entries` and `built-ins/Object/values` failing on exactly the
tests whose names say what they are about — `getter-removing-future-key.js` and
`getter-making-future-key-nonenumerable.js`, one of each in both directories —
and no row in "Open tasks" covered them. `Object.keys` fails in the same
neighbourhood, but on `Proxy`, which is a different gap.

**Evidence, engine against Node v22.22.3**, each statement run whole:

| statement | Node | engine before | engine after |
|---|---|---|---|
| `Object.entries({a:'A', get b(){delete this.c; return 'B';}, c:'C'})` | `[["a","A"],["b","B"]]` | `[["a","A"],["b","B"],["c",null]]` | `[["a","A"],["b","B"]]` |
| the same with `Object.values` | `["A","B"]` | `["A","B",null]` | `["A","B"]` |
| a getter making `c` non-enumerable | two entries | three entries | two entries |
| a getter making `c` non-configurable | three entries | three entries | three entries |
| an array whose getter at `0` sets `length = 1` | `[["0","z"]]` | `[["0","z"],["1",null],["2",null]]` | `[["0","z"]]` |
| a getter that adds `this.z` | two entries | two entries | two entries |
| a getter that changes a later key's value | `[1,2,9]` | `[1,2,9]` | `[1,2,9]` |
| `Object.keys` of the deleting object | `["a","b","c"]` | `["a","b","c"]` | `["a","b","c"]` |
| a symbol key, through either method | not a pair | not a pair | not a pair |

**The defect.** §20.1.2.22 and §20.1.2.23 answer through §7.3.24, whose Note
names the operation `EnumerableOwnProperties`: take `[[OwnPropertyKeys]]`, then
for each key **in turn** run `[[GetOwnProperty]]` on it, skip it if it is not
there or not enumerable, and read it. The engine wrote the loop without the
descriptor step — `for (key : reflected_own_keys(object, false)) read(key)` —
which is the same shape and a different operation. §7.3.24's own NOTE1 says why
the difference matters: the getter that runs during the iteration can change the
object, and the standard says "the `enumerable` attribute of the property is
checked *after* the keys have been collected, so that if the object's properties
are modified during the enumeration, the results are the actual properties
present at the time each is visited". That sentence is the bug report.

**The fix** is one helper, `enumerable_own_properties` in
`src/js/BuiltinsObject.cpp`, that checks the descriptor of each key as it reaches
it and skips one that has gone or stopped being enumerable; `Object.values` and
`Object.entries` both go through it. It builds on `descriptor_for`, the same
account `Object.getOwnPropertyDescriptor` gives, so a receiver the engine
describes specially (a cross-origin Window or Location) is handled by the same
code and not by a second derivation.

`Object.keys` is deliberately untouched: §20.1.2.17 filters the key list and
reads no value, and a getter cannot run during it, which the table above shows
still answering three keys for the object that yields two entries.

**Measured after:** test262 `built-ins/Object/entries` 19 → **20** of 21 and
`built-ins/Object/values` 16 → **18** of 20, which is the four tests named
above; the full run 15,419 → **15,423**, 0 lost. Every remaining failure in both
directories is `observable-operations.js`/`order-after-define-property.js`,
which need `Proxy`.

**What the change found under it: `dataset` had no descriptors at all.**
`make dom-conformance` went 678 → 677 on the first build, `dataset.dat` the
file: `Object.entries(element.dataset)` came back `[]` while `Object.keys` of the
same object listed `id,userName,xYZ,,upper`. A `DOMStringMap` reports its names
through a `keys` hook with no property table behind them, so
`descriptor_for` answered `undefined` for every name — invisible while the
method read the key list without asking, fatal once it asked. `DatasetState` now
answers `computed_property` (writable, enumerable, configurable, which is what
`data()` writes), the way `classList`, `NamedNodeMap` and the collections
already do. That is the second half of this phase and the reason the suite
carries a `dataset` case: a hook that reports keys without describing them is a
half-built exotic object, and the next caller to ask is the one that finds out.

**A near-miss worth recording.** The helper's first draft had a `read_values`
flag, and I passed `false` for `Object.values` — reasoning from the name rather
than the spec, since `values` reads every value it returns. The probe caught it
at once (`[null,null,null]`), but a suite written after the code instead of
beside it would have been written to match the mistake.
