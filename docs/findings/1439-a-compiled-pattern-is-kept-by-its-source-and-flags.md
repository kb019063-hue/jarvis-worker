# A compiled pattern is kept by its source and flags

Phase 1434 found the cost by accident. It was measuring why one WPT page ran
past ten minutes, found the harness's assertion log spending 62 of the 69 µs an
assertion cost, and turned the log off — and inside that log was `get_stack()`,
which builds `new RegExp(script_url + ":\\d+:\\d+")` for every assertion. The
page passes now, but 1.7 million assertions at 8 µs each still take 14 s, and
5.8 µs of a `new RegExp` was one of the reasons. The row that measurement
produced is this phase.

## What the row asked, and what it could not know

The row said two things were unmeasured: how the 5.8 µs divided between the
compile of the source and the construction of the object, and whether the
matching side had a question of its own. It is worth saying why the second
matters for the first: if the object were most of the 5.8 µs, a cache of the
compiled pattern would buy almost nothing and the row's answer would be "the
object, not the compile" — a true and useful answer, and not this phase.

**The compile is the cost.** With the cache in place, one construction of the
same 24-character pattern costs 2.2 µs instead of 6.0 µs, so 3.8 of the 5.8 was
`compile_raw`: flag validation, a `Program`, the node tree, the bytecode. The
remaining 2.2 µs is the object — a heap cell, its `lastIndex` property, the cache
key and the mutex — where Node v22.22.3 takes 1.0 µs for the same construction.
The row's other question is still open and now has its own figure: matching a
prebuilt pattern against a 31-character line is 2.7 µs, 45× Node's 0.06 µs.

## Why one `Program` may serve many objects

A cache is only as safe as what it shares, so the first work was reading what a
`Program` is. It is built once, in `compile_raw`, and after that:

- `run_match`, `exec_raw`, `build_match_array` and `update_legacy` all take
  `const Program&` — the matcher cannot write to it;
- `lastIndex`, the one thing per regexp that changes, is a property of the
  *object*: `make_regexp` puts the program in `cell->internal` and defines
  `lastIndex` on the cell;
- the bytecode is finalised during the compile (`finalize_bytecode` is called
  from `compile_raw`, and the matcher reads `entry_pc` and the instruction
  vector) — nothing is built lazily on the first match;
- the flags a pattern was compiled with live in the `Program` (`global`,
  `sticky`, `ignore_case`, …), which is why the flags must be part of the key and
  not only the source: `new RegExp("a.b", "s")` and `new RegExp("a.b")` are the
  same source and different patterns;
- nothing compares `internal` pointers for identity — `grep -rn 'internal\.get() ==\|program\.get() ==' src/js/` finds no such comparison — so sharing one cannot change an answer.

That is the whole case for sharing, and the suite is what holds it: 21 answers
about what a script can see, asserted in both interpreters, including the ones a
cache is most likely to get wrong — two objects' `lastIndex` moving
independently, `new RegExp(re)` copying into an object whose `lastIndex` starts at
0, Annex B's `compile()` replacing one object's pattern without touching the
other, and a source with a NUL in it (the key's separator, which a pattern may
contain).

## The two decisions a cache has to make

**What the key is.** Flags, a NUL, the source. Flags are drawn from `dgimsuvy`,
so a NUL can never be a flag and the split is unambiguous for every source,
including one that holds a NUL of its own — which is why the suite builds
`new RegExp("\0a")` beside `new RegExp("a")` and checks they are different
patterns.

**What happens when it is full.** 128 entries, and a full one is emptied rather
than aged. An LRU would need a list and a decision about what "recently" means
across threads; emptying is one line, bounded, and always correct — what it
holds can be built again. The cost of being wrong about the size is a compile,
which is what a page paid for everything before this phase. The suite evicts it
on purpose (300 distinct patterns) and then checks that an object made before
the eviction still matches, which is the thing a naive "delete the programs"
would get wrong.

**The lock.** `compile_raw` runs outside the mutex, so two threads that miss the
same pattern may both compile it, and one of the two is then discarded. Both are
valid, both do the same job, and the alternative — holding a global lock across a
parse — is worse than a duplicated compile for the one pattern a second thread
happens to want at the same moment.

**Errors are not cached.** An invalid flag, an unclosed group and an invalid
character class are thrown by `compile_raw` before anything is inserted, so a
page that asks a thousand times gets the same `SyntaxError` a thousand times,
with the same words. The suite asks twice and compares the messages.

## What the numbers say

In a page, with the old binary beside the new one and Node on the same box
(`make bench-js-core`, five interleaved runs, medians):

```text
case           engine   baseline   speedup       node     ratio
regexp         220.2ms     625.6ms     2.84x      44.0ms      5.0x
regexp-var     104.6ms     102.4ms     0.98x      48.8ms      2.1x
```

`regexp` is 100,000 constructions of one 24-character pattern; `regexp-var` is
20,000 constructions of 20,000 *different* patterns, the case where the cache
never answers twice and only its cost remains. 0.98× is the honest answer to
"does this make a page whose patterns are all distinct slower": not measurably,
though the insert is not free and a page that builds more than 128 distinct
patterns in a loop empties the map repeatedly.

Nothing else moved: `test262`'s `built-ins/RegExp` 1,866 pass before and after
with **0 moved either way**, the default test262 set 15,606 both, js-conformance
1,202/1,203, DOM 678/678, WPT 10,136/10,390 with 0 unlisted, the unit suites
1,238 (this one new) and 114 cross-origin checks, `verify-regexp` 588/588
against Node and 112/112 spec answers, and the GC stress run's 678/678.

## The lesson

An optimisation has two claims to prove and this one keeps them apart: that the
thing it takes away was really there (a compile inside every construction, 3.8 of
5.8 µs, measured on the old binary) and that nothing a script can observe
changed (21 answers in two interpreters, and every scoreboard unmoved). The
bench's second case exists for the third claim a cache usually gets away with
not making: what it costs when it never hits.

The row also shows what a measurement is worth a phase later. Phase 1434's row
said "5.8 µs, and the two things it does not know are how it divides and whether
the match has its own question"; one of the two was answerable in an afternoon,
and the other is now a number — 2.2 µs object and 2.7 µs match — rather than an
item on a list.
