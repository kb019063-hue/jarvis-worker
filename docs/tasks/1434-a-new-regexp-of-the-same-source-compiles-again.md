# A `new RegExp` of the same source compiles again

**A `new RegExp` of the same source compiles again, and in a loop that is the cost.** Phase 1434
measured the page `encoding/encodeInto-tail-unmodified.any.js` against the WPT
harness and found that `get_stack()` builds `new RegExp(script_url + ":\\d+:\\d+")`
once per assertion: 29 ms for 5,000 constructions of the same
`/\\btestharness.js:\\d+:\\d+/`, 5.8 µs each, where a `test()` on a 31-character
line that follows costs 2.7 µs. The engine keeps no compiled pattern keyed by
source and flags — `grep -rn 'regexp_cache\|pattern_cache\|compiled_patterns' src/ include/`
finds nothing — so every construction parses and compiles the source it is
given, however many times it has been given it before. That is not a
correctness question (§22.2.3.1 makes each call its own object), and a browser's
cache is an optimisation inside its own compilation; this engine has the
optimisation nowhere.

**What is not known** is how the 5.8 µs divides: the compile of that one pattern
(24 characters, a `\b`, a `\d` class twice and an alternation-free group) or the
`RegExp` object's construction and its property table. A closed `test()` is
2.7 µs on a 31-character string, so the *matching* side has its own question to
answer before a cache's size can be judged.

**Not to be confused with** the Annex B statics row (row 53, `RegExp.compile`
and the legacy getters), which is about behaviour and not this.

## Files

`src/js/BuiltinsRegExp.cpp` (`js_regexp_create`, which is `make_regexp(compile(pattern, flags))`),
`include/litebird/js/JsBuiltins.hpp`, `tools/conformance/verify_regexp.py`

## Described in

[`docs/phases/1434-the-assertion-log-nobody-reads.md`](../phases/1434-the-assertion-log-nobody-reads.md),
[`docs/findings/1434-the-assertion-log-nobody-reads.md`](../findings/1434-the-assertion-log-nobody-reads.md);
`tests/wpt/README.md` (the section on the listed failures)

## Note

Measure with a page, not `--run-js`: the 5.8 µs was measured in a page, and a
sandbox's timing in a script is a different instrument. A cache must not change
what a caller sees: two `new RegExp` calls with the same source are two objects
with their own `lastIndex`, and a `global` or `sticky` regexp's state lives on
the object.
