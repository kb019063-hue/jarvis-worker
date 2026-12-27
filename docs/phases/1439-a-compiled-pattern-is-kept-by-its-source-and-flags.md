# A compiled pattern is kept by its source and flags

Phase 1434 measured what an assertion costs in a page and found the harness
building `new RegExp(script_url + ":\\d+:\\d+")` for every one of them: 5.8 µs
for a 24-character pattern, where matching the same pattern against a
31-character line is 2.7 µs. `grep -rn 'regexp_cache\|pattern_cache' src/ include/`
found nothing, so this engine compiled a pattern every time it was handed one —
including the RegExp that `String.prototype.match`, `split` and `replace` make
per call when their pattern is a string. This phase keeps the compiled form by
its source and flags, as a browser's compiler does, and nothing a script can see
changes: every `new RegExp` is still its own object with its own `lastIndex`,
`source`, `flags` and prototype.

Measured in a page (`make bench-js-core`, medians of five interleaved runs of the
binary before and after the change, with Node on the same box): building one
24-character pattern 100,000 times went from **625.6 ms to 220.2 ms**, 2.84×
faster and 5.0× Node's 44.0 ms where it was 14×. A page that builds 20,000
*distinct* patterns — where the cache never answers — is unchanged: 102.4 ms
before, 104.6 ms after. Every other case of the bench is unchanged within noise
(0.96–1.05×), and so is every scoreboard.

## What was wrong

`js_regexp_create` is two statements:

```cpp
JsValue js_regexp_create(const std::string& pattern, const std::string& flags) {
    return make_regexp(compile(pattern, flags));
}
```

and `compile` was `compile_raw(pattern, flags, true)` every time: validate the
flags, build the `Program`, parse the source into a node tree, finalise the
bytecode. Nothing kept the answer. A page's hot loop over one pattern — or the
harness's `get_stack`, which builds the same pattern for every assertion — paid
the whole compile per call, and so did `"a,b".match("b")`, which makes a RegExp
from a string.

The row (`docs/tasks/1434-a-new-regexp-of-the-same-source-compiles-again.md`)
was written from the Phase 1434 measurement and named the two things it did not
know: how the 5.8 µs divided between the compile and the object, and whether the
matching side had a question of its own first. The first is answered by this
phase: with the compile taken away, one construction costs **2.2 µs** — the heap
object, its `lastIndex` property, the cache key, and the mutex — where Node
takes 1.0 µs for the same pattern.

## What changed

`src/js/BuiltinsRegExp.cpp`, above `compile`:

- `g_program_cache`, an `std::unordered_map<std::string, std::shared_ptr<Program>>`,
  bounded at **128** entries, and the mutex a worker's thread needs;
- `program_cache_key(pattern, flags)` is the flags, a NUL, and the source. Flags
  are only ever `dgimsuvy`, so the NUL cannot be a flag and the key cannot be
  ambiguous whatever the source holds — including a source with a NUL in it,
  which the suite tests;
- `compile_cached` looks the key up under the lock, compiles **outside** it (two
  threads that miss the same pattern may both build it, which is what costs and
  not what is wrong), and inserts under the lock again; a full cache is emptied
  rather than aged, because what it holds can always be built again;
- a syntax error is never cached: `compile` catches `RegExpSyntaxError` and
  `RegExpRangeError` exactly as before, so an invalid source or flag throws the
  same words on the thousandth call as on the first.

Sharing one `Program` between objects is sound because nothing in it changes
after `compile_raw` returns one: the matcher takes it as `const Program&`,
`lastIndex` lives on the RegExp object and not in the pattern, the flags are read
out of the `Program`, and no code compares `internal` pointers for identity
(`grep` for `internal.get() ==` finds none). A `Program` holds no realm state, so
one cache serves every realm and every worker.

The rest is the measurement and the record:

- `tools/bench/bench_js_core.py` gained two cases, `regexp` (the same
  24-character pattern 100,000 times) and `regexp-var` (20,000 distinct
  patterns), so the row can be re-measured and the second case is the guard
  against a cache that costs a page whose patterns are never reused;
- `tests/suites/1439-a-compiled-pattern-is-kept-by-its-source-and-flags.cpp`
  is the behaviour the cache must not break, in both interpreters where the
  bytecode compiler can take it;
- the task row is struck in `AGENTS.md` and the task file says what is left.

## The suite

Twenty-one answers, each asserted in the tree-walker and in the bytecode VM
except two the bytecode compiler does not take yet (`class R extends RegExp`, and
a regexp literal as a call argument, both named in the file):

- two constructions of one source are two objects with their own `lastIndex`,
  and moving one's through `exec` does not move the other's;
- the flags are part of what is kept: `a.b` with and without `s` answers
  differently, `ABC` with and without `i` likewise;
- a kept pattern matches what a fresh one does, with named groups, the `d`
  indices, and a `g` pattern carrying its position between calls;
- `new RegExp(re)` copies source and flags into a new object whose `lastIndex`
  starts at 0, including the `new RegExp(re, "i")` form;
- Annex B's `compile()` replaces one object's pattern and leaves an object made
  from the same source alone;
- an invalid flag or an unclosed group throws the same message twice;
- a source holding a NUL is not the source without it (the key's separator);
- 300 distinct patterns evict the cache and an object made before the eviction
  still matches;
- `match`, `split`, `replace` and `search` with a string pattern, and a `replace`
  with a constructor-made global pattern;
- a `RegExp` subclass gets its own object and prototype, and a plain `new
  RegExp` is not an instance of it;
- `\p{L}` under `gu`, and a source with a `/` in it read back by `toString`.

## Measured

`python3 tools/bench/bench_js_core.py build/litebird --baseline /tmp/litebird-before-regexp-cache --reps 5`
on this two-core sandbox, Node v22.22.3:

```text
case           engine   baseline   speedup       node     ratio
regexp         220.2ms     625.6ms     2.84x      44.0ms      5.0x
regexp-var     104.6ms     102.4ms     0.98x      48.8ms      2.1x
```

and every other case of the bench within noise of the old binary (`global`
1.05×, `loop` 1.01×, `property` 1.05×, `call` 0.96×, `recursion` 1.01×,
`array` 0.99×, `method` 1.01×).

Per construction, in `--run-js`, 20,000 of them: 6.0 µs before, 2.2 µs after.

What did not move:

```text
test262 built-ins/RegExp   1866 pass before and after, 0 pass moved either way
test262 default set        15606 pass both, 80 fail both
js-conformance             1202 / 1203, 90 / 90 probe
dom-conformance            678 / 678
wpt                        10136 / 10390 in 208 files, 254 listed, 0 unlisted
unit suites                1238 (this suite is one of them), 114 cross-origin checks
verify-regexp              588 / 588 against Node, 112 / 112 spec answers
verify-gc-stress           678 / 678 cases agreed
```

## What is left

- **The remaining 2.2 µs is the object, not the pattern**: a heap cell, a
  `lastIndex` property defined through the property map, and the key string
  built and hashed for the lookup. Node's 1.0 µs says there is room; this phase
  does not claim it.
- **The matching side has its own number**: `test()` on a prebuilt pattern over a
  31-character line is 2.7 µs, 45× Node's 0.06 µs, and that is where the
  encoding page's remaining 8 µs per assertion lives.
- **A pattern's own state is still per object**, as it must be: the cache shares
  the compiled form and nothing else.
