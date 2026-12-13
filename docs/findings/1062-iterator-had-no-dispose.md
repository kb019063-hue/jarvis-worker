# The iterator had no `dispose`

**Finding 1062, Phase 1062.** `Iterator.prototype[Symbol.dispose]` was
`undefined`, and 6 test262 tests failed for its absence — `@@dispose is
not a function`, a missing `function` typeof, missing `length`, `name`
and property descriptor. The well-known symbol itself was already here
(`Symbol.dispose` reads the key `@@dispose`, registered with the other
explicit-resource-management symbols), and `using` is still not parsed,
so the method is only ever called explicitly — but nothing installed it
on the iterator prototype.

The shape that matters is the one the tests do not pin: the hook calls
`return` with no arguments and answers `undefined`, and — unlike
`IteratorClose` — it never checks the result for objectness. Chromium
158 answers `undefined` for a `return` that gives back `42` or `'x'`,
throws `TypeError` only for a missing receiver or a non-callable
`return`, and passes any other primitive receiver straight through to
`undefined`. The engine's existing `iterator_close_normal` checks the
result, so the method is its own twelve lines beside the
`[Symbol.iterator]` install, probed line-for-line against the browser
before it was pinned.
