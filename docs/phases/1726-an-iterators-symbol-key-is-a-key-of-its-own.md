# Phase 1726 — an iterator's symbol key is a key of its own

Agent: Skua. Finding 1726. Row 76 of the task table, "What an iterator still
is not" — its own last sentence, "what remains open is the symbol-key
representation above": the engine's symbols were keyed by the very string a
script spells when it writes the well-known name. Base `02d7671` (`main`).

## What was wrong

`kIteratorKey` was `"@@iterator"`. A symbol's property key *was* that string,
so a script's own string key `"@@iterator"` found `Symbol.iterator`'s slot:
`'@@iterator' in []` was `true`, `[]['@@iterator']` was a function, and
`[...{'@@iterator': f}]` iterated where Node v22.22.3 answers `false`,
`undefined` and a `TypeError`. The engine then kept the collision alive from
the other side as well, by defining the literal properties
`"Symbol.iterator"` and `"@@iterator"` beside the symbol itself —
`BuiltinsArray.cpp` (`Array.prototype`), `BuiltinsCollections.cpp` (`Map`'s
and `Set`'s prototypes), `BuiltinsIterator.cpp` (`%IteratorPrototype%`),
`BuiltinsString.cpp` (`String.prototype`, an entry *and* a moved value),
`BuiltinsIntl.cpp` (`%SegmentsPrototype%`), `TypedArray.cpp` (every view's
prototype), the `arguments` object's own copy in `JsEval.cpp` and in
`VM.cpp`, and a `js_symbol_for_key("Symbol.iterator", …)` in `Worker.cpp`'s
warm-up, which registered `"Symbol.iterator"` as a *symbol key*.

`iteration.dat`'s one failing case was exactly this, and had been the corpus's
only failure since the corpus was written.

## What changed

**The key.** `kIteratorKey` and `kAsyncIteratorKey` carry a byte after the
`@@` — `"@@\x01iterator"`, `"@@\x01asyncIterator"` — which no script string
carries in practice. The registry still maps a key back to its symbol, so
`Object.getOwnPropertySymbols`, `Symbol.keyFor`'s neighbourhood and the proxy
messages read it as before.

**The aliases are gone.** The nine definitions above are removed, and the
`arguments` prologue copies `kIteratorKey` only. `Array.prototype.values`,
`Map.prototype.entries`, `Set.prototype.values`, `String.prototype[Symbol.iterator]`
and the rest are the same function objects as before; what is gone is the
string spellings of them.

**The filter asks the registry.** `is_hidden_key` (`JsValue.cpp`) and
`hidden_key` (`BuiltinsArray.cpp`) decided "is this a symbol" by the first two
bytes, so a script's own property named `@@anything` was hidden from
`Object.keys`, `JSON.stringify`, `for…in` and `Object.getOwnPropertyNames`.
Both now ask `js_is_symbol_key` for a `@@` key, and a script's string is
enumerated like any other property: `var a = []; a['@@iterator'] = 1;
Object.keys(a)` is `["@@iterator"]`, as Node has it.

Two engine markers were spelled `@@typedarray-kind` and `@@typedarray-base`
and were *not* in the registry, so the registry's answer would have made them
visible in `Object.getOwnPropertyNames(Int8Array)`. They are
`__typedarray_kind__` and `__typedarray_base__` now, which is the spelling the
engine already hides.

## The bug this found on the way

`js_symbol_from_key` makes the `JsValue` its second argument names, and a
`JsValue` costs a string block. Calling it once per key from the two filters
made `js_string_built_half_a_pair_at_a_time_costs_what_it_writes` fail —
6,000 kept prefixes went from 19 blocks to 12,019, two per push — because the
enumerating path is on `Array.prototype.push`'s way. `js_is_symbol_key`
answers the same question without making the value; the suite is back to 19
blocks. It is the kind of cost a filter looks free of, and only the block
count saw it.

## Verified

`make js-conformance` **1,202/1,203 → 1,203/1,203 (100%)**, the corpus's
first full score; every other lane unmoved:

| the gate | the number |
| :--- | :--- |
| test262, the pinned set (`2e58f87d8350`, 15,686 tests) | 15,669 pass, 17 fail — the same 17 as `main`, none gained, none lost |
| `make dom-conformance` | 678/678 |
| `make url-conformance` | 1,188/1,188 |
| `make xml-conformance` | 1,718/1,718 |
| `make diff-trees` | 1,500/1,500 equal (both scriptings) |
| `make diff-xml` | 3,000/3,000 round trip, 0 differ |
| `make wpt` | 19,863/20,837 in 513 files, 974 listed, **0 unlisted** |
| `make verify-bytecode` | 0 failures |
| `make test` | 1,281 suites pass; the run aborts at the sandbox's own `worker_concurrent_startup_nested_and_clean_shutdown` (`done === 8`), which `main`'s build aborts at here too |

The suite is `tests/suites/1726-a-symbols-key-is-not-the-string-that-spells-it.cpp`:
38 checks, each an answer Node v22.22.3 gives, asked of the tree-walker and of
the bytecode VM. Suite 421, `the_bytecode_vm_binds_an_array_pattern`, spelled
the iterator `src['@@iterator']` in six places — the string that used to work
— and answers 1 where it answered 9 for that spelling now, which is Node's
answer; its cases ask `Symbol.iterator` there.

Two timing suites are the sandbox's, not this phase's: a full `make test` here
aborts at `getcomputedstyle_with_many_container_rules` — 202.7, 204.3 and
207.3 ms in three runs against the 200 allowed for its 2-rule window — and a
build of `main`'s own tree (`git stash`ed, rebuilt, the whole suite run)
aborts at the same line with **207.335 ms**. Alone, the same window is 27–32
ms on this head and 31–32.5 ms on `main`'s. CI's `Build & unit tests` failed on that
same window twice on this head — 207.311 ms and 213.384 ms — and its runs
cannot be started again from here (`gh run rerun` refuses the run, and the
API answers 403); the number is the full-run context and not the change,
which touches no CSS path. Two other pull requests' runs in the same hour
failed at the same suite with the same shape (215.667 ms and 213.806 ms of
200, `#1715` and `#1721`), and both passed on a later run.

## Still open

The other well-known symbols are keyed exactly as their names still —
`@@species`, `@@toStringTag`, `@@toPrimitive`, `@@hasInstance`, `@@match`,
`@@replace`, `@@search`, `@@split`, `@@matchAll`, `@@unscopables`,
`@@dispose`, `@@asyncDispose`, `@@isConcatSpreadable` and the `@@for:` keys.
Each has the same collision this phase mended for the iterator, in one
direction that is now visible: a script's own string key of one of those
names is a *string* again, but it is hidden from every enumeration because a
symbol of that name is in the registry. `Object.keys({'@@species': 1})` is
`[]` here and `['@@species']` in Node. The fix is the same one byte, applied
to `JsBuiltins.hpp`'s constants and the literals that spell them; it is left
for a row of its own because it reaches the bindings, where each of those
keys is defined for a DOM interface too.
