# A `JSON.parse` reviver is told the text it read, since Phase 405

**A `JSON.parse` reviver is told the text it read, since Phase 405** ([`docs/phases/405-the-reviver-was-never-told-what-it-read.md`](docs/phases/405-the-reviver-was-never-told-what-it-read.md), [finding 405](docs/findings/405-the-text-was-there-and-the-reviver-could-not-see-it.md)): §25.5.1/§25.5.5 give a reviver a third argument, a context Record `{source}` holding the text the value was written as, and this engine called it with two. That is the half that makes Phase 393's `JSON.rawJSON` useful — a number too large for a `double` parses to `Infinity`, and only the original text can write it back out: `JSON.stringify(JSON.parse('{"a":1e1000}', function (k, v, c) { return typeof v === "number" ? JSON.rawJSON(c.source) : v; }))` is `{"a":1e1000}`, where before `c` was `undefined`.

**The asymmetry is the trap:** §25.5.1 makes the Record only for a value that is not an Object, so a nested object and array get `{}` with no `source` while a nested primitive gets one — and the root gets the whole text trimmed, so `JSON.parse(' 1 ')` gives `"1"`. The source is a `std::map` keyed by the **holder and the key** the value was put under, because a primitive has no identity to key on; the parser records each span as it goes and `internalize` looks the pair up. Red on three engines — no third argument (fails `arguments.length` is 2), `source` on every value including containers (fails `'source' in c` for `[]`'s element), and an untrimmed root (fails `" 1 "`); two of the first three assertions written for it were themselves wrong and Node corrected them (`[1]`'s element 0 *does* have a source; the root is visited, so `[true,false]` yields three entries).

**Resolved in Phase 541 (finding 541):** a duplicate key's span is the **last** one written — the reviver is visited once per property with the last writer's value, so its context says what *that* value was written as, which is what Node v22.22.3 answers in every shape (`{"a":1,"a":22}` gives value 22 with source "22"); Phase 471's suite had asserted first-wins while citing the same Node, and its duplicate-key expectations were rewritten from fresh probes. And the spans are now recorded only when a reviver will read them — §25.5.5's own step order (ToString, then IsCallable, then the parse) asks the question before the parse — which measured 4,570 → about 1,900 ms for ten parses of a 2.1 MB, 200,000-primitive document, with a reviver parse unchanged. The remaining clause is history: `Array.fromAsync`/`Promise.try` landed in Phases 412 and 490.

**Extended in Phase 555 (finding 555):** test262 built-ins/JSON runs 140 of 166 — the 10 failures that were engine defects (Number/String wrapper conversion with the hint the call gives, the replacer list's ToString of wrapper items, the space argument's slot dispatch and float truncation, the reviver walk's CreateDataProperty write-back, and a forward-replaced value losing its parse source) are fixed; the 26 that remain need Proxy (19), BigInt literals (6) or $262 (1).

**Phase 600 (finding 600)** fixes a further source-matching edge: `internalize` uses SameValue instead of strict equality so changing a later `-0` to `+0` (or vice versa) invalidates its source. A 62-check suite includes object/array holders, unchanged signs, underflow, getters and duplicate-key spelling; Node v26.13.1 agrees, and test262 stays 140/166. See [`docs/phases/600-json-reviver-same-value.md`](docs/phases/600-json-reviver-same-value.md) and [`docs/findings/600-json-reviver-source-used-strict-equality.md`](docs/findings/600-json-reviver-source-used-strict-equality.md).

**Phase 607 (finding 607)** fixes source ancestry for moved parsed containers: a descendant may use its source-table entry only while every ancestor matches its own eligible parse record. Reusing a parsed object through a replacement branch no longer recovers its old descendant sources; original locations and unrelated siblings retain theirs. The 42-check suite passes in Node v22.22.3; the saved base fails 40. See [`docs/phases/607-json-reviver-source-ancestry.md`](docs/phases/607-json-reviver-source-ancestry.md), [`docs/findings/607-json-reviver-sources-followed-moved-objects.md`](docs/findings/607-json-reviver-sources-followed-moved-objects.md).

**Phase 610 (finding 610)** fixes array traversal: capture length once and visit every integer index below it, including holes and non-enumerable elements, without visiting extra named properties. Keys are streamed instead of preallocated; arguments remain on the object path. The 29-check suite agrees with Node v22.22.3; the saved base fails 16 and JSON test262 stays 140/166. See [`docs/phases/610-json-reviver-array-indices.md`](docs/phases/610-json-reviver-array-indices.md), [`docs/findings/610-json-reviver-arrays-used-own-keys.md`](docs/findings/610-json-reviver-arrays-used-own-keys.md).

**Phase 617 (finding 617)** fixes reviver write-back: use CreateDataProperty, not Set, resetting configurable own descriptors and bypassing inherited setters without invoking author reflection hooks. Rejected sealed/frozen/nonextensible/readonly-length definitions are ignored; true abrupt completions propagate. Fifty checks match Node; the saved base fails 34. Array indices share Array methods' existing own-index writer. See [`docs/phases/617-json-reviver-defines-data-properties.md`](docs/phases/617-json-reviver-defines-data-properties.md) and [`docs/findings/617-json-reviver-assignment-was-not-a-definition.md`](docs/findings/617-json-reviver-assignment-was-not-a-definition.md).

## Files

`src/js/BuiltinsJson.cpp`, `src/js/BuiltinsObject.cpp`, `src/js/BuiltinsArray.cpp`

## Described in

[Phase 393](docs/phases/393-a-number-the-double-could-not-hold.md), [finding 393](docs/findings/393-the-number-was-a-double-and-the-text-was-lost.md); ECMA-262 §25.5.1, §25.5.3.1, §25.5.5

## Note

**A reviver's `source` is the value's own span, not the document's** — `JSON.parse('  1  ')` gives `"1"`. Key the map by `(holder, key)`, never by value identity: a primitive has none

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `1` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
