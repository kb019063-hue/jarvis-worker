# A `JSON.parse` reviver is told the text it read, since Phase 405

**A `JSON.parse` reviver is told the text it read, since Phase 405** ([`docs/phases/405-the-reviver-was-never-told-what-it-read.md`](docs/phases/405-the-reviver-was-never-told-what-it-read.md), [finding 405](docs/findings/405-the-text-was-there-and-the-reviver-could-not-see-it.md)): §25.5.1/§25.5.5 give a reviver a third argument, a context Record `{source}` holding the text the value was written as, and this engine called it with two. That is the half that makes Phase 393's `JSON.rawJSON` useful — a number too large for a `double` parses to `Infinity`, and only the original text can write it back out: `JSON.stringify(JSON.parse('{"a":1e1000}', function (k, v, c) { return typeof v === "number" ? JSON.rawJSON(c.source) : v; }))` is `{"a":1e1000}`, where before `c` was `undefined`.

**The asymmetry is the trap:** §25.5.1 makes the Record only for a value that is not an Object, so a nested object and array get `{}` with no `source` while a nested primitive gets one — and the root gets the whole text trimmed, so `JSON.parse(' 1 ')` gives `"1"`. The source is a `std::map` keyed by the **holder and the key** the value was put under, because a primitive has no identity to key on; the parser records each span as it goes and `internalize` looks the pair up. Red on three engines — no third argument (fails `arguments.length` is 2), `source` on every value including containers (fails `'source' in c` for `[]`'s element), and an untrimmed root (fails `" 1 "`); two of the first three assertions written for it were themselves wrong and Node corrected them (`[1]`'s element 0 *does* have a source; the root is visited, so `[true,false]` yields three entries).

**Phase 647** ([notes](../phases/647-json-source-recording.md), [finding](../findings/647-unused-json-source-strings.md)) avoids copying primitive source substrings when there is no callable reviver. The duplicate-key span is last-wins and was already asserted and compared with Node in Phase 541; source ancestry is tested in Phase 607.

**Phase 1104** ([notes](../phases/1104-json-reviver-source-span.md), [finding](../findings/1104-json-reviver-source-span.md)) removes that copy: `ParsedSource` holds the span of the value's text as a `std::string_view` into the parse's own `text`, so the parse no longer copies; `internalize` builds the `std::string` once, for every value that carries a source, immediately before it calls the reviver. The parse's `text` outlives every entry of the map — it is a local of `JSON.parse`, held until `internalize` returns — so the span stays valid and nothing observable changes; the suite of Phase 1104 passes on the old implementation too, because it asserts the same texts. Measured on 13 December 2026 with a reviver that ignores `source`, over 50,000 long-string values, in five alternating runs: peak RSS 66.4 MB on `main` and 62.6 MB here; wall time within noise (0.377 s and 0.367 s medians). A reviver that reads every `source` still materialises one string per value.

**Still open:** nothing in the source map. ~~`Array.fromAsync`/`Promise.try` are still absent~~ **`Array.fromAsync` is done in Phase 412** ([`docs/phases/412-array-from-async.md`](docs/phases/412-array-from-async.md), [finding 412](docs/findings/412-from-async-was-only-ever-a-promise-away.md)): §23.1.3.1 awaits every value and the mapper's result, prefers `@@asyncIterator` to `@@iterator`, falls back to the array-like path, and rejects rather than throwing — with the one throw step 2 has for a `this` that is not a constructor. A built-in has no frame to park, so the await is the blocking loop `eval_await` runs off the interpreter, written out in `BuiltinsArray.cpp`. Fourteen probes compared line for line with Node v22.22.3, identical; `make test` 465/465.

**test262 does not move and that is expected: the pinned commit predates the method, so it has no `Array.fromAsync` cases.** `Promise.try` landed in Phase 490 from ECMA-262 §27.2.4.9 because Node v22.22.3 did not implement it.

**Fixed in Phase 441 (finding 441, [`docs/phases/441-array-from-async-closes-its-source.md`](docs/phases/441-array-from-async-closes-its-source.md), [`docs/findings/441-array-from-async-did-not-close-the-iterator.md`](docs/findings/441-array-from-async-did-not-close-the-iterator.md)):** one Iterator Record now caches `next` once before result construction, the sync source uses CreateAsyncFromSyncIterator, and AsyncIteratorClose awaits `return` while preserving the caller's throw (even `throw undefined`). It closes only at the mapper call/result-await, CreateDataPropertyOrThrow, and safe-integer-limit sites; `next`/await/step/`done`/`value` failures do not close. Phase 415's probe treated Node's `closed=1` on rejected `next` as the oracle; that was V8's deviation, and Phase 441 pins the spec's no-close behavior instead. `make test` and the before/after conformance totals are in the phase report.

## Files

`src/js/BuiltinsJson.cpp`

## Described in

[Phase 393](docs/phases/393-a-number-the-double-could-not-hold.md), [finding 393](docs/findings/393-the-number-was-a-double-and-the-text-was-lost.md); ECMA-262 §25.5.1, §25.5.3.1, §25.5.5

## Note

**A reviver's `source` is the value's own span, not the document's** — `JSON.parse('  1  ')` gives `"1"`. Key the map by `(holder, key)`, never by value identity: a primitive has none
