# Phase 1077 — Annex B's legacy `RegExp` statics, and `compile`

- **Finding:** [1077 — The legacy `RegExp` statics did not exist, and `compile` did not work](../findings/1077-the-legacy-regexp-statics-were-not-there.md)
- **Task:** [Annex B.2.5's legacy `RegExp` statics and `RegExp.prototype.compile`](../tasks/1077-the-legacy-regexp-statics-and-compile.md)
- **Suite:** `tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp`
- **Pull request:** `#1077`
- **Date:** 2026-12-11

## What was wrong

Annex B.2.5 gives a realm fourteen legacy static properties on `%RegExp%` —
`input`/`$_`, `lastMatch`/`$&`, `lastParen`/`$+`, `leftContext`/`` $` ``,
`rightContext`/`$'` and `$1`–`$9` — and §22.2.7.2 writes them after every
successful match, from **every** door a match comes through (`exec`, `test`,
`Symbol.match`, `Symbol.replace`, `Symbol.search`, `Symbol.split` and the
`String.prototype` methods that reach them). None of them existed here:
`RegExp.$1` was `undefined` and a script that keeps a match in `input` across
calls, which is what these statics are for, had nothing to read. `$1`–`$9` were
not even reserved — a script could have had them as ordinary globals.

`RegExp.prototype.compile` existed and did too little: it read the receiver
through `program_of` and threw at a plain object, but B.2.5.1 also asks the
receiver's `[[LegacyFeaturesEnabled]]` and refuses a `class R extends RegExp`
instance — and Node does not.

## What changed

### 1. One slot beside the realm, not one per expression (`JsOps.hpp`)

`JsIntrinsics` gains a `LegacyRegExpStatics` — `input`, the subject of the last
successful match, its `[[Match]]` ends, and every capture's span, a negative
start for a group that did not take part — held in a `shared_ptr` beside the
intrinsics. B.2.5.3 keeps the seven slots on `%RegExp%` of the realm, which is
the shape that makes a second realm start empty and makes a pattern that
outlives its realm find the state gone rather than dangling.

**The gate that reads `[[LegacyFeaturesEnabled]]` is not in the engine**, and it
is not because it is not in Node: `new (class R extends RegExp)("b").exec("abc")`
leaves `RegExp.input` `"abc"` in Node v22.22.3, so every `RegExpBuiltinExec`
writes the realm's slot. The gate that *is* real is per attempt: a failed match
writes nothing.

### 2. The writer (`BuiltinsRegExp.cpp`)

`update_legacy` is called by `exec_raw` twice: on the early return where
`lastIndex` is past the end (a failure that still hands the subject over), and
after `run_match`. It records the subject, the whole match's ends and the span
of each group. The readers are nineteen accessor properties installed on the
constructor after `RegExp.escape`, in the order `Object.getOwnPropertyNames`
reports them in Node — `input`, `$_`, `lastMatch`, `$&`, `lastParen`, `$+`,
`leftContext`, `` $` ``, `rightContext`, `$'`, then `$1` … `$9` — each with its
own getter and setter function object, `{ enumerable: false, configurable:
true }`, the getter of length 0 and the setter of length 1.

Where the engine differs from a plain reading of B.2.5.2 it is because Node
does, measured rather than assumed:

- **the getters are not branded.** `get.call({})`, `get.call(null)` and a
  getter borrowed into another realm all answer the stored string. test262's
  `legacy-accessors/*/this-not-regexp-constructor.js` and
  `this-subclass-constructor.js` are `esid: pending` and fail in Node for the
  same reason (25 of the 62 files of `annexB/built-ins/RegExp` fail there);
- **the setters are inert.** `RegExp.lastMatch = 5` coerces nothing and stores
  nothing, so a Symbol — which ToString refuses — is accepted. Only
  `input`/`$_` write, and their setter is `ToString(argument)`: `= 5` reads back
  `"5"`, `= undefined` reads `"undefined"`, and a call with no argument reads
  `"undefined"` too;
- **`lastParen` is the span of the *highest-numbered* group**, not the last
  that took part: `/(a)|(b)/.exec("a")` answers `""`, and so does
  `/(a)(b)?/.exec("a")`;
- **`input` moves only on a success**: `/zzz/.test("abc")` leaves it, and the
  captures, exactly as they were.

### 3. What the twenty are named, and why it is not what Node calls them

Each of the twenty is its own function object with its own `name` — that is
what B.2.5.2 asks and what a script can see — and `String(getter)` is the
source text of a native, which the harness behind
`built-ins/Function/prototype/toString/built-in-function-object.js` reads as
`function get <IdentifierName>? () { [native code] }`. `$&`, `$+`, `` $` `` and
`$'` are not `IdentifierName`s. Node names all twenty `get $&` all the same,
prints `function get $&() { [native code] }`, and fails that file itself
(measured: it stops on its own `Error.prepareStackTrace` first). This engine
gives those four the bare name `get`/`set` — so the source text is
`function get() { [native code] }`, which parses — and the other sixteen
`get input`, `set $1` and the like. A helper, `accessor_name`, is the whole of
it.

### 4. `compile` (`BuiltinsRegExp.cpp`)

The brand check on the receiver stays (`program_of`), and what B.2.5.1 step 2
would add to it — a refusal of a subclass instance — does not, because Node
accepts `new R("a").compile("b")`. The argument's program is shared rather than
copied, so `q.compile(/b/i)` takes the source, the flags and the matcher of the
argument, `compile(/a/, "g")` still throws the "Cannot supply flags…" TypeError,
and `compile()` on a plain object is still a TypeError.

## Verification

The suite's whole probe is one string, run under Node v22.22.3 and under
`build/litebird --run-js`, the two outputs diffed — **identical, 24 lines** —
and the expected text in the suite is that output, copied, not written from
memory.

- `make -j2 suite SUITE=tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp` — 1 suite passed.
- `make -j2 test` — **980** suites, all passed (the new one included).
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188,
  `make xml-conformance` 1718/1718, `make wpt` 9570/9824 with 0 unlisted,
  `make diff-trees` 1500/1500 — every score unchanged.
- Paired test262, `python3 tools/conformance/run_test262.py --binary
  before=/tmp/mainwt/build/litebird --binary now=build/litebird` (the default
  directories, 15,686 tests): before **15453**, now **15453**, **0 gained, 0
  lost** — read three times, on the branch point (`c28f7f4`) and after each
  merge of `main` (`6fb21c2c`, `96dec67b`, `05acccec`), the same to the test
  every time. The directories are the ones a change to functions, classes,
  prototypes and property definition can move, and `annexB` is not among them;
  the directory that asks about this feature is run below.
- `python3 tools/conformance/run_test262.py --binary before=… --binary now=…
  annexB/built-ins/RegExp`: **36 → 37 of 62, 1 gained, 0 lost**. The one is
  `annexB/built-ins/RegExp/prototype/compile/B.RegExp.prototype.compile.js`.
  The 25 that remain fail in Node v22.22.3 as well: the same 62 files, run
  through the harness by a script beside the runner (26 fail there, one more
  than here because Node has no duplicate-named-group parsing), fail on the
  same three things — 17 are the `esid: pending` receiver branding and
  `set`-is-undefined cases (`prop-desc`, `this-not-regexp-constructor`,
  `this-subclass-constructor`), 7 need the `$262` harness object this runner
  does not provide (`this-cross-realm-*`), and `this-subclass-instance.js` is
  the one the standard and Node disagree about and this engine follows Node
  on.
- `make -j2 test` after merging `main` to `05acccec`: **995** suites, all
  passed. `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188,
  `make xml-conformance` 1718/1718, `make wpt` 9570/9824 with 0 unlisted,
  `make diff-trees` 1500/1500, `make diff-xml` 3000 trees with 0 differing —
  the merged tree, unchanged.
- The whole suite, `python3 tools/conformance/run_test262.py --binary
  before=/tmp/mainwt/build/litebird --binary now=build/litebird
  built-ins language annexB`: before **39,091**, now **39,092**, **1 gained, 0
  lost**, and the one is the `compile` file named above — read the same on the
  trees of `main` at `6fb21c2c`, `96dec67b` and `05acccec`. `docs/metrics.json`
  carries the figure.

## What is still open

The four `$262` files need the harness object, which is a row of the table
already. Nothing else here wants doing: the twenty names, the reader and writer
of every one of them, and `compile` answer as Node does.
