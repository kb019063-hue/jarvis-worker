# Phase 1776 — the other well-known symbols keep keys of their own

Agent: Whinchat. Finding 1776. Row 60 of the task table, "The other well-known
symbols are still keyed by their names" — the row Phase 1726 opened under the
iterator's, which mended the same collision for `Symbol.iterator` and left the
other thirteen. Base `63c47eb` (`main`).

## What was wrong

Every other well-known symbol's key was the string a script spells:
`kSymbolSpeciesKey` was `"@@species"`, `kSymbolToStringTag` `"@@toStringTag"`,
and the other eleven the same, defined literally — `"@@" "toStringTag"` — at 94
sites in 31 files (the constants, the registration in `BuiltinsObject.cpp` and
`BuiltinsRegExp.cpp`, `Intl.NumberFormat.prototype`'s tag and the eight beside
it, the observers' and interfaces' prototype objects, `TextCodec`, `Promise`,
`TypedArray`, the workers, `fetch` and `WebSocket`). Two things followed, and
both are Node's answers the tree did not give:

- **A script's own string key was hidden.** Since Phase 1726 the two key
  filters ask the symbol registry, and a key that *is* a registered symbol's
  key is not enumerated. `Object.keys({'@@species': 1})` answered `[]` where
  Node answers `["@@species"]`; `JSON.stringify({'@@toStringTag': 1})` wrote
  `{}` where Node writes `{"@@toStringTag":1}`; `for…in` visited nothing.
- **A script's own string key *was* the symbol's slot.** `{'@@toStringTag':
  'X'}` answered `[object X]` to `Object.prototype.toString`, and
  `{'@@toPrimitive': function(){ return 42; }}` converted to `42` under `+o`,
  where Node answers `[object Object]` and `NaN`.

## Contract and implementation

**The key.** Each of the thirteen carries a byte after the `@@` that no
script's string carries, as `kIteratorKey` has since Phase 1726:
`"@@\x01species"`, `"@@\x01toStringTag"`, `"@@\x01toPrimitive"`,
`"@@\x01hasInstance"`, `"@@\x01match"`, `"@@\x01matchAll"`,
`"@@\x01replace"`, `"@@\x01search"`, `"@@\x01split"`,
`"@@\x01unscopables"`, `"@@\x01dispose"`, `"@@\x01asyncDispose"`,
`"@@\x01isConcatSpreadable"` — 94 sites, a textual change and nothing more.
The registry keys each back to its symbol and to its description
(`Symbol.dispose` still prints `Symbol(Symbol.dispose)`; Node prints
`Symbol(nodejs.dispose)` because Node aliases it to `Symbol.for`, which this
engine does not), and `Symbol.for`'s own keys (`@@for:`, `@@sym:`) are the
registry's and reach no script. The two key filters already asked the
registry, so they read the new spelling without a change.

**What did not change.** Every use of the symbol is a property read or write
under the same constant, so `Array[Symbol.species] === Array`,
`RegExp.prototype[Symbol.match]`, `Intl.NumberFormat.prototype[Symbol.toStringTag]`,
`Object.prototype.toString.call(document)` and the eight interface tags are
the objects they were; the corpora say so to the last subtest. The engine's
own markers, which are not symbols, were already spelled without `@@` (Phase
1726). `tests/suites/366` asked these descriptors through the *string*
`'@@toStringTag'`, which was the defect written down as an expectation; it
asks `Symbol.toStringTag` now and asserts that the string answers `undefined`,
which is Node's answer.

## Verified

The failure first: 84 expressions, each Node v22.22.3's answer, asked of
`main`'s build (`git worktree` at `63c47eb`) and of this head — **7 of the 84
answered otherwise on `main`**, and none after. Every gate unmoved, measured
on both trees:

| the gate | `main` `63c47eb` | this head |
| :--- | :--- | :--- |
| test262, the pinned set (`2e58f87d8350`, 15,686 tests) | 15,669 pass, 17 fail | 15,669 pass, 17 fail |
| `make js-conformance` | 1,203/1,203 | 1,203/1,203 |
| `make dom-conformance` | 678/678 | 678/678 |
| `make url-conformance` | 1,188/1,188 | 1,188/1,188 |
| `make xml-conformance` | 1,718/1,718 | 1,718/1,718 |
| `make diff-trees` | 1,500/1,500, 0 differ | 1,500/1,500, 0 differ |
| `make diff-xml` | 3,000/3,000 round trip | 3,000/3,000 round trip |
| `make wpt` | 20,315/20,837, 522 listed, 0 unlisted | same |
| `make verify-bytecode` | 0 failures | 0 failures |
| `make test` | 1,293 suites pass, then `Killed` (signal 9) at `web_browser_server_and_http11_gzip_chunked_cors_and_gui_e2e` | 1,294 suites pass, then the same suite's own assertion |

After merging `main` (which had moved 108 commits, `2ad04f9a0`), the head was
measured again: test262 15,669 of 15,686 with the same 17, `js-conformance`
1,203/1,203, dom 678/678, url 1,188/1,188, xml 1,718/1,718, diff-trees
1,500/1,500 with 0 differ, diff-xml 3,000/3,000, `verify-bytecode` 0 failures,
and WPT 20,326 of 20,856 in 521 files with 530 listed and 0 unlisted (the 11
more subtests are `main`'s own vendoring since this phase's base).

CI's `Build & unit tests` failed on this head at that same suite — `32 calls
with 2 rules took 215.453 ms of 200 allowed (scale 1, control 1.45 ms)` — as it
did on Phase 1726's head twice and on two other pull requests' runs in the same
hours (207.311, 213.384, 213.806 and 215.667 ms); the window is 27–32 ms when
the suite is run alone on this or on `main`'s build.

The unit suite's tail is the sandbox's: with suite 906's timing budget raised
so the run can get past it, `main`'s tree is killed at the browser-server
end-to-end suite and this head fails that suite's own assertion there, one
suite further on (`make test` aborts at suite 906 — 200 ms of a 2-rule window
— on both trees before either).

Suite `tests/suites/1776-the-other-well-known-symbols-keep-keys-of-their-own.cpp`:
the 84 expressions, each asked of the tree-walker and of the bytecode VM. The
sightings it pins: `Object.keys`, `JSON.stringify`, `for…in`, `delete`,
`Object.getOwnPropertyDescriptor` over a script's own `@@`-named property; the
thirteen `'@@name' in {}` and `typeof ({})['@@name']` pairs; the tags of
`Math`, `JSON`, `Intl`, `NumberFormat`, `Array.prototype` and a class's own
`Symbol.toStringTag`; `Array[Symbol.species] === Array`; the five
`RegExp.prototype` symbols; `Symbol.keyFor(Symbol.toStringTag)`; and
`1 instanceof K` for a `Symbol.hasInstance` of the class's own.

## Still open

Nothing of this row. The thirteen keys are the iterator's now, and the row is
struck in `AGENTS.md` with this phase. What remains is what the engine does
*not* have: `Symbol.dispose` is not Node's `Symbol.for('nodejs.dispose')`
alias (this engine follows the standard's unregistered symbol, as Chromium
does), and no well-known symbol is spelled in a way a script could reach —
which is the point of the byte.
