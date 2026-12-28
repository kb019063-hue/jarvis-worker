# Finding 1011 — the two dispose symbols were the half that needed no `using`

`typeof Symbol.dispose` and `typeof Symbol.asyncDispose` answered `"undefined"`.
ES2026's explicit resource management (§6.1.5.1) adds both as well-known
symbols, and four test262 tests in `built-ins/Symbol` fail on nothing else.

The comment that had deferred them
(`docs/tasks/reflect-get-and-reflect-set-use-the-receiver-they-are-given.md`,
line 7) said they were "deliberately deferred with `using`, which the engine
does not parse". That is true of the *feature* and not of the two symbols: a
well-known symbol is a property of the `Symbol` constructor with fixed
attributes, and no parser is involved in making one. The half that needs
`using` is the disposal — nothing calls a `[Symbol.dispose]` method here, and
nothing does after this change either.

`src/js/BuiltinsObject.cpp` installs both beside the six well-known symbols
that were already there (`iterator`, `asyncIterator`, `hasInstance`,
`toPrimitive`, `toStringTag`, `unscopables`), through the same
`js_symbol_for_key` call, with flags `0` — not writable, not enumerable, not
configurable, which is exactly §6.1.5.1's table for a well-known symbol and
means a script can neither replace nor delete either name.

**Verified.** `make suite SUITE=tests/suites/1011-the-well-known-dispose-symbols-exist.cpp`
passes, and `python3 tools/conformance/run_test262.py built-ins/Symbol` goes
76/98 to 80/98. The whole default set goes 15,449 to 15,453 of 15,686 with
nothing lost (`python3 tools/conformance/run_test262.py`, one run of each
build). The four mended tests are `dispose/prop-desc`, `dispose/no-key`,
`asyncDispose/prop-desc` and `asyncDispose/no-key`; the eighteen still failing
in that directory each need `$262` or `Proxy`.

**Not Node's description.** Node v22.22.3 describes these `nodejs.dispose` and
`nodejs.asyncDispose`, which is Node's own registry key and not the standard's
text; the descriptions here are `"Symbol.dispose"` and `"Symbol.asyncDispose"`,
as they are for every other well-known symbol in this engine. Test262 asks for
neither, so nothing is graded on it.
