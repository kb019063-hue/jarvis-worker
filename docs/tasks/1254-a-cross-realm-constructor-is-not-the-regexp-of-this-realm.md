# A cross-realm `RegExp` constructor is the `%RegExp%` the legacy getters check for

**Closed in Phase 1290** ([phase](../phases/1290-the-browser-does-not-brand-the-legacy-accessors.md),
[finding](../findings/1290-the-standard-and-the-browser-disagree.md)): **no
engine change.** B.2.5.2's `SameValue(C, thisValue)` step is real, and V8 does
not implement it — Chromium `158.0.8127.0` answers `Reflect.get(RegExp,
'input', other.RegExp)` with the stored string, as Node v22.22.3 does, and as
this engine already does. A brand check was written and trialed: 41 probes,
**main 0 differ, with it 26 differ and 0 mended** — a loss with no mend on any
graded lane, so it was withdrawn. The six `this-cross-realm-constructor.js`
tests stay failing, which is the browser's answer and not the engine's fault.
What the same boards measured (a second realm's accessors reading the first
realm's statics in the harness; `Reflect.get` with the receiver omitted) is on
the phase page for whoever takes either.

**Six tests of B.2.5.2's legacy accessors now run, and all six fail: the
getters of this realm accept a `RegExp` constructor of another realm as their
receiver, where the standard asks for this realm's `%RegExp%` and nothing
else.**

They were invisible until Phase 1254 gave the test262 runner its `$262`
object: each of the six needs `$262.createRealm()`, and until then the runner
answered `createRealm is not a function`, which reads as the runner's gap and
not the engine's. With a second realm, the tests run and the engine answers:

```
python3 tools/conformance/run_test262.py $(ls build/test262/test262-*/test/annexB/built-ins/RegExp/legacy-accessors/*/this-cross-realm-constructor.js | sed 's|.*/test/||')
  annexB/built-ins/RegExp/legacy-accessors/index/this-cross-realm-constructor.js:        fail  RegExp.$1 getter throws for cross-realm receiver — Expected a TypeError to be thrown but no exception was thrown at all
  annexB/built-ins/RegExp/legacy-accessors/input/this-cross-realm-constructor.js:        fail  RegExp.input getter throws for cross-realm receiver — ...
  annexB/built-ins/RegExp/legacy-accessors/lastMatch/this-cross-realm-constructor.js:    fail  ...
  annexB/built-ins/RegExp/legacy-accessors/lastParen/this-cross-realm-constructor.js:    fail  ...
  annexB/built-ins/RegExp/legacy-accessors/leftContext/this-cross-realm-constructor.js:  fail  ...
  annexB/built-ins/RegExp/legacy-accessors/rightContext/this-cross-realm-constructor.js: fail  ...
  6 tests run, 0 pass, 6 fail
```

The standard's step is the same in each: *"Let R be the this value. If
`SameValue(R, %RegExp%)` is false, throw a `TypeError` exception."*
`%RegExp%` is the constructor of the realm the **getter** belongs to, so a
`RegExp` built in a second realm is not it and must throw. The engine's
`js_make_regexp_static_getter` (`src/js/BuiltinsRegExp.cpp`, the six legacy
accessors installed by `install_annex_b_regexp_statics`) refuses a receiver
that is not *a* `RegExp` constructor — the realm check is what is missing.

The sibling half is already right and is the reason this is one defect and not
two: `this-not-regexp-constructor.js` and `this-subclass-constructor.js` pass
in both the engine and Node v22.22.3, so the getters do refuse what is not a
`RegExp` constructor at all; they accept one from the wrong realm.

~~**Still open:** all of it — the receiver test is an identity test against this
realm's `%RegExp%`, and the six places it is asked are one helper.~~ **Not the
engine's:** the test is the standard's and the browser does not make it; see the
closing paragraph above and finding 1290.

## Files

`src/js/BuiltinsRegExp.cpp`

## Described in

[phase 1254](../phases/1254-the-262-the-engine-can-answer.md),
[finding 1254](../findings/1254-the-detached-buffer-tests-were-counted-against-the-engine.md)
