# Phase 1011 — the well-known dispose symbols exist

`Symbol.dispose` and `Symbol.asyncDispose` were absent: `typeof` answered
`"undefined"` for both. ES2026's explicit resource management (§6.1.5.1)
defines them as well-known symbols beside `Symbol.iterator`, and four test262
tests under `built-ins/Symbol/dispose/` and `built-ins/Symbol/asyncDispose/`
ask for nothing else — two that the property is a symbol with the standard's
attributes, two that `Symbol.keyFor` answers `undefined` for it.

Both are now installed in `src/js/BuiltinsObject.cpp` where the other six
well-known symbols are, with flags `0` (not writable, not enumerable, not
configurable). Nothing else changed: `using` is not parsed by this engine, no
disposal runs through either symbol, and the `Symbol` constructor's own
answers are otherwise as they were.

## What this is not

The task that mentioned them deferred the two symbols "with `using`". The
`using` half is real and stays open: the parser does not accept a `using`
declaration, and adding the symbols does not add one. What the deferral got
wrong is that the symbols are not surface that waits for a parser — they are
two fixed properties, and the four tests that grade them need no declaration
to be parsed at all.

## Verification

* `make suite SUITE=tests/suites/1011-the-well-known-dispose-symbols-exist.cpp`:
  one suite passes. It asserts both types, identity (each symbol is one value,
  the two differ), the three attributes on each property, that a strict
  assignment throws `TypeError` and `delete` answers `false`, that neither is
  an `Object.keys` entry, and that `Symbol.keyFor` answers `undefined` for
  both.
* `python3 tools/conformance/run_test262.py built-ins/Symbol`: 76 of 98 pass
  before, 80 after; the four mended tests are named above. The other eighteen
  failures in that directory each need `$262` or `Proxy`, which the engine
  does not have.
* `python3 tools/conformance/run_test262.py` (the 21 default directories,
  15,686 tests): 15,449 pass before, 15,453 after, 0 lost.
* `make -j2 test`: 955 engine suites pass, 114 cross-origin checks, 0
  failures (954 before this suite was added).

## Still open

`using` and `await using` declarations, `DisposableStack`, `AsyncDisposableStack`,
and `SuppressedError` — the rest of explicit resource management — are absent.
`Symbol.dispose` and `Symbol.asyncDispose` are the names a disposer is looked
up by; nothing looks one up yet.
