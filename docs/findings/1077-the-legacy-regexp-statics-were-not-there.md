# Finding 1077 — The legacy `RegExp` statics were not there, and `compile` did not work

- **Phase:** [1077 — Annex B's legacy `RegExp` statics, and `compile`](../phases/1077-the-legacy-regexp-statics-and-compile.md)
- **Task:** [Annex B.2.5's legacy `RegExp` statics and `RegExp.prototype.compile`](../tasks/1077-the-legacy-regexp-statics-and-compile.md)
- **Date:** 2026-12-11

## Root cause

Two things, and both are absences rather than mistakes.

**The statics did not exist.** B.2.5.2 gives a realm fourteen such properties on
`%RegExp%`, and §22.2.7.2 writes them after every successful match. The engine
had none of them: `RegExp.$1` was `undefined` and `RegExp.input` was not a
property at all. Since a match could come through seven doors (`exec`, `test`,
`Symbol.match`, `Symbol.replace`, `Symbol.search`, `Symbol.split` and the
`String.prototype` methods built on them), a fix that hung the state on
`RegExp.prototype.exec` alone would have answered nothing for half of them.

**`compile` had the brand check and nothing else.** It read its receiver through
`program_of`, so a plain object threw, and it did the two things B.2.5.1 asks
next — a `RegExp` argument shares its matcher, a string argument is compiled
with the flags — but it did *not* carry B.2.5.1 step 2's `[[LegacyFeaturesEnabled]]`
refusal of a subclass instance, and it had no state to carry.

There was no last-match state anywhere in the engine to read: `MatchResult`
lives for the length of one call, and captures are spans found by the matcher,
not a record the realm keeps.

## The fix

`JsIntrinsics` holds a `LegacyRegExpStatics` in a `shared_ptr` — the input, the
subject of the last successful match with its ends, and a `(start, end)` per
group with a negative start for one that did not take part. `exec_raw` calls
`update_legacy` after `run_match` and on its `lastIndex`-past-the-end early
return (a failure, which writes nothing). Nineteen accessor properties are
installed on the constructor after `RegExp.escape`; `compile` accepts a
subclass instance and shares the argument's program.

Three parts of the standard are deliberately not followed, each because Node
v22.22.3 does not follow them and Node is the only oracle there is (the
`chrome.sh` trial wants `/tmp/sandbox/build/reference`, which does not exist in
this sandbox): the getters are not branded to `%RegExp%`, the setters are inert
and coerce nothing, and `compile` accepts a subclass instance. The four
`this-not-regexp-constructor`/`this-subclass-constructor` families are
`esid: pending`, and Node fails them for the same reason this engine does.

The one place this engine does **not** copy Node is the `name` of the four
getters whose static is not an `IdentifierName`. Node names them `get $&` and
`String(getter)` is then not a parseable `NativeFunction`, which fails
`built-ins/Function/prototype/toString/built-in-function-object.js` — a file
`main` passed. Those four answer `get`/`set` here and the file passes. It is a
deliberate, measured deviation, not an oversight: the deviation is visible in
`desc.get.name` and nowhere a reader sees a page.

A second, smaller thing the phase fixed in passing, found by its own suite:
`lastParen` must be the span of the group with the **highest number**, not of
the last one that participated — `/(a)|(b)/.exec("a")` is `""` — and a
`matched` flag has to gate all seven readers, since a `/()/.exec("")` leaves
nothing to slice.

## Bite proof

Against a binary of `origin/main` (`c28f7f4`) on the same tree: the suite's
probe fails there on its first line (`RegExp.input` is `undefined`, and
`Object.getOwnPropertyDescriptor(RegExp, "$1")` is `undefined`), and the engine
now answers all 24 lines of it exactly as Node v22.22.3 does. Paired test262 on
`annexB/built-ins/RegExp` reads 36 → 37 of 62 with 0 lost; the default
directories read 15,453 → 15,453; `make test` grows by this suite alone and
nothing else moves.
