# `Iterator.concat`, `Iterator.zip` and `Iterator.zipKeyed` exist

The joint-iteration statics do not exist here at all: `Iterator.concat` is
`undefined`, and so are `Iterator.zip` and `Iterator.zipKeyed`. Chromium 158
has all three — `concat(...items)` sequencing its inputs end to end,
`zip(inputs, { mode })` pulling them in step (`shortest` by default,
`longest` padding with `undefined`, `strict` throwing on a mismatch),
`zipKeyed` dealing the same steps into fresh null-prototype objects keyed as
written (an exhausted key stays present, padded) — and 118 test262 tests
fail for their absence (39 `built-ins/Iterator/concat`, 36 `zip`, 43
`zipKeyed`): `X is not a function`, missing property descriptors, missing
`length`.

Each input must be an object (`Iterator.concat(42)` and `Iterator.zip([42])`
are both a `TypeError` in Chromium). `concat` is lazy — each argument's
`@@iterator` method is read once at call time but called only when its
source's turn comes — while `zip`/`zipKeyed` set up eagerly: options,
then the consumed outer iterator or the snapshotted key list, all before
the helper is returned. The results are iterator helpers with the shared
`%IteratorHelperPrototype%` (`map` works on them, `return` forwards). The
engine's helper machinery from Phase 531 (`IteratorHelperData` kinds,
`run_helper_next`, the installed `next`/`return`) is the shape to follow:
three new kinds beside Map/Filter/Take/Drop/FlatMap, installed on the
`Iterator` constructor as non-constructible functions.

**Done in Phase 982** ([phase](docs/phases/982-iterator-concat-iterator-zip-and-iterator-zipkeyed-exist.md),
[finding](docs/findings/982-concat-zip-and-zipkeyed-were-undefined.md)):
three helper kinds with reverse-order closing, the three zip modes, per-key
zipKeyed padding, and a `return()` that completes-before-closing from
suspended-start. 103 of the 122 pass, +99 with 0 lost on the paired run;
the 19 left fail identically before and after (BigInt literals that never
parse, `Proxy` traps the engine does not have).

**Done in Phase 1008** ([phase](docs/phases/1008-iterator-prototype-includes-and-join.md),
[finding](docs/findings/1008-iterator-prototype-lacked-includes-and-join.md)):
`Iterator.prototype.includes` and `Iterator.prototype.join` in
`src/js/BuiltinsIterator.cpp`, with no-coercion `skippedElements` validation,
`SameValueZero`, `ToString(separator)` before `next` lookup, nullish element
elision, UTF-16 surrogate concatenation, and spec normal/abrupt `IteratorClose`.
60 of the 62 tests in `built-ins/Iterator/prototype/{includes,join}` pass
(+55 gained, 0 lost; `built-ins/Iterator` moves from 516 to 571 / 684); the
2 remaining failures parse a `0n` BigInt literal.

**Done in Phase 1101** ([phase](../phases/1101-promise-allkeyed-and-allsettledkeyed-exist.md),
[finding](../findings/1101-promise-allkeyed-and-allsettledkeyed-were-undefined.md)):
`Promise.allKeyed` and `Promise.allSettledKeyed` in `src/js/Promise.cpp`,
with the two own-property questions their walk asks in
`src/js/BuiltinsObject.cpp`. 81 of the 89 tests in
`built-ins/Promise/{allKeyed,allSettledKeyed}` pass, 79 gained and 0 lost on
the paired run; the 8 left need a `Proxy` the engine does not have (6) or
parse a BigInt literal (2).

**Still open:** nothing in this task. `windows` and `chunks` moved to their
own task ([1013](1013-iterator-windows-and-chunks-exist.md)) and are done in
Phase 1013 ([phase](../phases/1013-iterator-prototype-windows-and-iterator-prototype-chunks-exist.md)):
73 tests, no oracle anywhere — Chromium 158 answers `undefined` — so the
Stage 4 proposal text led instead.

## Files

`src/js/BuiltinsIterator.cpp` (three helper kinds, three statics,
`includes` and `join`), `src/js/Promise.cpp` and
`src/js/BuiltinsObject.cpp` (the keyed combinators and their key list),
`tests/suites/982-*.cpp`, `tests/suites/1008-*.cpp`, `tests/suites/1101-*.cpp`

## Described in

The iterator-sequencing and joint-iteration proposals (`sec-iterator.concat`,
`sec-iterator.zip`, `sec-iterator.zipKeyed`); the await-dictionary proposal
(`sec-promise.allkeyed`, `sec-promise.allsettledkeyed`, Stage 3); test262
`built-ins/Iterator/{concat,zip,zipKeyed}/*` and
`built-ins/Promise/{allKeyed,allSettledKeyed}/*`;
`tools/conformance/run_test262.py`; Chromium 158 via
`tools/watch/chrome.sh` (Node v22.22.3 predates all three)

## Note

The oracle is Chromium, not Node: Node answers `undefined` for every one of
these names. Probe each behavior there first — input validation, laziness,
mode handling, `return` forwarding, abrupt-completion closing — then pin it
in the suite. The spec text rides in the tests' `info` blocks (`closure …
Return gen`): the engine's helper objects play the generator's part, as the
Phase 531 kinds do. For the keyed combinators there is no engine oracle
either — Node v22.22.3 and Chromium 158 answer `undefined` for both — so the
await-dictionary proposal text led, and test262's 89 tests check the reading.
