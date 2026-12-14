# Annex B.2.5's legacy `RegExp` statics and `RegExp.prototype.compile`

**Annex B.2.5's legacy `RegExp` statics, and `RegExp.prototype.compile`, since Phase 1077** ([`docs/phases/1077-the-legacy-regexp-statics-and-compile.md`](docs/phases/1077-the-legacy-regexp-statics-and-compile.md), [finding 1077](docs/findings/1077-the-legacy-regexp-statics-were-not-there.md)): an engine that runs a page written for a 1999 browser has to answer `RegExp.input`, `RegExp.$1` and the like, because that is where such a page keeps the match it just made. This engine had none of the fourteen. `RegExp.$1` was `undefined` and `RegExp.input` was not a property at all, so a script that matched once and read `$1` a hundred lines later read nothing — and `$1`–`$9` were not even reserved, so a page could have taken them as ordinary globals.

The state is one slot beside the realm (`JsIntrinsics::LegacyRegExpStatics`, in a `shared_ptr`): the input, the subject of the last successful match with its ends, and a `(start, end)` per group with a negative start for a group that did not take part. `exec_raw` is what writes it — after `run_match` and on the `lastIndex`-past-the-end early return, which is a failure and writes nothing — so all seven doors a match can come through (`exec`, `test`, `Symbol.match`, `Symbol.replace`, `Symbol.search`, `Symbol.split` and the `String.prototype` methods built on them) write the same slot, and a `class R extends RegExp` instance writes it like any other. Nineteen accessor properties are installed on the constructor after `RegExp.escape`, each with its own getter and setter function object, `{ enumerable: false, configurable: true }`, length 0 and 1.

Three points of B.2.5.2 were deliberately not followed, because Node v22.22.3 does not follow them and Node was the only oracle this sandbox had: the getters were not branded to `%RegExp%`; the setters were inert and coerced nothing, so a Symbol was accepted; and `lastParen` is the span of the **highest-numbered** group, not the last that participated (`/(a)|(b)/.exec("a")` is `""`). Phase 1115 followed the first two against both oracles (Chromium 158 measured with `tools/watch/chrome.sh` answers exactly as Node: unbranded, a setter on every name — the standard leads the browser, and the note in #1115 carries the second measure and the `leg` pattern for `docs/rules/landing.md`): the nineteen getters brand their receiver now, and only `input`/`$_` have a setter, with `ToString` of the argument, as before. The third stands. Only `input`/`$_` write.

`compile` keeps its brand check (`program_of`, so a plain object throws) and drops what B.2.5.1 step 2 would add — the `[[LegacyFeaturesEnabled]]` refusal of a subclass instance — for the same reason: Node accepts `new R("a").compile("b")`. A `RegExp` argument shares its program (source, flags and matcher); `compile(/a/, "g")` is still the "Cannot supply flags…" TypeError.

One measured deviation from Node: it names all twenty accessors `get $&`, `set $&` and so on, which makes `String(getter)` a `NativeFunction` whose name is not an `IdentifierName` — and `built-ins/Function/prototype/toString/built-in-function-object.js`, which `main` passed, fails on it (Node fails it too, on its own `Error.prepareStackTrace`). The four statics that are not identifiers (`$&`, `$+`, `` $` ``, `$'`) are named `get`/`set` here, so the source text is `function get() { [native code] }` and the file passes.

**Still open:** the seven `this-cross-realm-*` files want the test262 `$262` harness object, which no runner in this tree provides; that gap is named by several tasks and is none of this one's. The `esid: pending` cases this row once named — `prop-desc` on a name whose setter B.2.5.2 leaves undefined, `this-not-regexp-constructor`, `this-subclass-constructor` — are Phase 1115's and pass now (finding 1115). What remains of the standard and Node disagreeing is the `compile` case B.2.5.1 step 2 would refuse and the `lastParen` span above.

## Files

`src/js/BuiltinsRegExp.cpp`, `include/litebird/js/JsOps.hpp`, `tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp`

## Described in

ECMA-262 Annex B.2.5.1 (`RegExp.prototype.compile`), B.2.5.2 (the fourteen static properties), B.2.5.3 (`GetLegacyRegExpStaticProperty`), §22.2.7.2 (`RegExpBuiltinExec` and `UpdateLegacyStaticProperties`); [`docs/phases/1077-the-legacy-regexp-statics-and-compile.md`](docs/phases/1077-the-legacy-regexp-statics-and-compile.md)

## Note

Measured against Node v22.22.3 at first, and, since Phase 1115, against Chromium 158 as well: `tools/watch/chrome.sh` wants its reference browser in `$WATCH_SANDBOX/build/reference`, which npm puts there on first use when `WATCH_SANDBOX` is the repository root (measured 14 December 2026). The suite's probe is the script that was run under `node` and under `build/litebird --run-js`, its two outputs diffed, so the expected lines in the C++ are a copy of that output and not a reading of the standard.
