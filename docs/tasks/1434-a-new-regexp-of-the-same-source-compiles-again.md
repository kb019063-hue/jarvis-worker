# A `new RegExp` of the same source compiles again

**A `new RegExp` of the same source compiled again, and in a loop that was the cost, until Phase 1439.**
Phase 1434 measured the page `encoding/encodeInto-tail-unmodified.any.js` against
the WPT harness and found that `get_stack()` builds
`new RegExp(script_url + ":\\d+:\\d+")` once per assertion: 29 ms for 5,000
constructions of the same `/\\btestharness.js:\\d+:\\d+/`, 5.8 µs each, where a
`test()` on a 31-character line that follows costs 2.7 µs. The engine kept no
compiled pattern keyed by source and flags — `grep -rn
'regexp_cache\|pattern_cache\|compiled_patterns' src/ include/` found nothing — so
every construction parsed and compiled the source it was given, however many
times it had been given it before, and so did the RegExp that
`String.prototype.match`, `split` and `replace` make per call when their pattern
is a string.

**Phase 1439** ([`docs/phases/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md`](../phases/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md),
[finding 1439](../findings/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md))
keeps the compiled `Program` by the flags and the source in a bounded,
mutex-guarded cache of 128, above `compile` in `src/js/BuiltinsRegExp.cpp`, and
nothing a script can see changed: each `new RegExp` is still its own object with
its own `lastIndex`, `source`, `flags` and prototype, a syntax error still throws
the same words every time, and `new RegExp(re)` still copies. Measured in a page
with the binary before and after (`make bench-js-core`, five interleaved runs,
medians): 100,000 constructions of one 24-character pattern **625.6 ms → 220.2 ms**,
2.84× faster and 5.0× Node's 44.0 ms where it was 14×; 20,000 *distinct* patterns
102.4 ms → 104.6 ms, unchanged, which is the case where the cache never answers
twice. `test262`'s `built-ins/RegExp` 1,866 pass before and after with 0 moved
either way, the default test262 set 15,606 both, and every other scoreboard
unmoved. Two cases of `tools/bench/bench_js_core.py` and the suite
`tests/suites/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.cpp` (21
answers in both interpreters) hold it.

**What is left.** The 5.8 µs divided, and the compile was 3.8 of it: **one
construction now costs 2.2 µs**, which is the heap cell, the `lastIndex` property
defined through the property map, and the key string built and hashed for the
lookup — where Node v22.22.3 takes 1.0 µs for the same construction, so there is
room a phase could claim. The matching side has its own number and its own row
here: `test()` on a prebuilt 24-character pattern over a 31-character line is
**2.7 µs, 45× Node's 0.06 µs**, and that is where the encoding page's remaining
8 µs per assertion lives, and where the tree-walker's own speed row points.

## Files

`src/js/BuiltinsRegExp.cpp` (`js_regexp_create`, which is `make_regexp(compile(pattern, flags))`,
and the cache above `compile`), `include/litebird/js/JsBuiltins.hpp`,
`tools/bench/bench_js_core.py`,
`tests/suites/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.cpp`,
`tools/conformance/verify_regexp.py`

## Described in

[`docs/phases/1434-the-assertion-log-nobody-reads.md`](../phases/1434-the-assertion-log-nobody-reads.md),
[`docs/findings/1434-the-assertion-log-nobody-reads.md`](../findings/1434-the-assertion-log-nobody-reads.md);
[`docs/phases/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md`](../phases/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md),
[finding 1439](../findings/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.md);
`tests/wpt/README.md` (the section on the listed failures)

## Note

Measure with a page, not `--run-js`, when the figure is going into a document: the
5.8 µs and the 2.2 µs were measured in a page (`make bench-js-core`), and a
sandbox's timing in a script is a different instrument. A cache must not change
what a caller sees: two `new RegExp` calls with the same source are two objects
with their own `lastIndex`, and a `global` or `sticky` regexp's state lives on
the object. A pattern's source may hold a NUL, which is why the key's separator
is one only because flags are drawn from `dgimsuvy`.
