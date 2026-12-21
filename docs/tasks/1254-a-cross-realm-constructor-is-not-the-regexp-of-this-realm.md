# A cross-realm `RegExp` constructor is the `%RegExp%` the legacy getters check for

~~**Six tests of B.2.5.2's legacy accessors now run, and all six fail: the
getters of this realm accept a `RegExp` constructor of another realm as their
receiver, where the standard asks for this realm's `%RegExp%` and nothing
else.**~~ **Done in Phase 1306**
([phase](../phases/1306-the-legacy-regexp-statics-refuse-a-receiver-not-this-realms-regexp.md),
[finding](../findings/1306-the-legacy-accessors-took-any-receiver.md)):
the receiver rule — `SameValue(R, %RegExp%)`, R the this value — is asked by
all twenty accessors, getter and setter alike, through one wrapper in
`install_regexp_builtins` (`src/js/BuiltinsRegExp.cpp`; the accessors have
moved and been renamed since this task was written, and the helper stands in
one place among them). The receiver family was wider than this row's six: the
`not-regexp-constructor` and `subclass-constructor` siblings were failing too
by the time the row was taken, and the focused directory went 1/24 → 19/24,
eighteen receiver tests gained, none lost. The brand is the constructor's
payload address, retained as nothing. One deliberate deviation, measured:
Chromium 158.0.0 and Node v22.22.3 answer the stored string for every
receiver; the standard and test262 ask the throw, and the row took the
standard's side — `tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp`
reads the throw on its `unbranded` and `no-argument` lines now, and the five
prop-desc failures (test262's inert-setter demand, which Node refuses) stay
out of scope. `tests/suites/1306-a-cross-realm-regexp-is-not-this-realm-s-regexp.cpp`
holds the law in one realm and across an iframe realm. Nothing of this row is
left.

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

**Nothing is still open.** The receiver test is an identity test against this
realm's `%RegExp%`, asked in one place by the twenty accessors, and the six
places it is asked were one helper before they were one wrapper.

## Files

`src/js/BuiltinsRegExp.cpp`

## Described in

[phase 1254](../phases/1254-the-262-the-engine-can-answer.md),
[finding 1254](../findings/1254-the-detached-buffer-tests-were-counted-against-the-engine.md)
