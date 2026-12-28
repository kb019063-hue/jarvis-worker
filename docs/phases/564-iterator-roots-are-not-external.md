# Phase 564 — Iterator roots are not external

Phase 92 moved each built-in iterator's native step into an `IteratorState`.
Because `std::function` is opaque to the collector, `js_make_iterator` also
accepted a vector of JavaScript values for `trace_extra` to mark. Several
callers then held the same `JsValue` twice: once in the step capture and once
in that traced vector.

That duplicate is observable in this engine's handle-counting collector. During
the counting pass it sees the traced vector but cannot see through the
`std::function`. A source array therefore has two handles and only one counted
heap reference. The mismatch makes it look externally rooted. The unreachable
iterator is reclaimed by the collection, but its source survives until a later
collection releases the opaque capture.

## One store, visible to both sides

`IteratorState` now owns the root vector alongside the step and completion
flag. A step has this shape:

```cpp
bool step(const std::vector<JsValue>& roots, JsValue& value);
```

Callers read JavaScript values from `roots` instead of capturing a second copy.
The iterator cell's `trace_extra` weakly observes the state and marks the same
vector. The weak pointer does not add a native owner; the cell remains the sole
owner of its state.

The change is mechanical across all users of `js_make_iterator`:

- Array iterators read their generic receiver from `roots.front()`;
- RegExp String Iterators read their cloned matcher there;
- FormData iterators read their FormData receiver there;
- Map, Set, and URLSearchParams keep their existing source root without an
  opaque `JsValue` capture;
- String iterators have no JavaScript root and accept the common step shape.

Prototype identity, shared `next` methods, live iteration, completion latching,
and result-object creation are unchanged.

## Boundary oracle

`tests/suites/564-iterator-roots-are-not-external.cpp` checks three independent
properties:

1. Array, Map, Set, String, RegExp match-all, FormData, and URLSearchParams
   iterators still produce their ordinary values.
2. An array-like receiver and Map entries reachable only through live iterators
   survive a collection and remain readable.
3. Twenty and two hundred discarded iterators from every family leave flat
   one-collection residue.

Before the repair, the third check reports `Array:20->200` and aborts. With the
single root store it passes. This is specifically a one-collection oracle:
calling GC repeatedly before measuring would hide the bug by letting the next
collection reclaim the source retained by the first.

## Verification

- standalone Phase 564 suite: passes after the repair;
- bite proof with the old opaque capture: fails at `Array:20->200`;
- implementation checkpoint: **595/595** engine suites pass;
- integrated normal and ASan/UBSan runs: **608/608** engine suites and
  **114/114** cross-origin checks pass in each build; after the subsequent
  `main` refreshes, the final normal tree passes **613/613** and **114/114**;
- normal conformance: JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718**, and WPT **9570/9824** with no unlisted failures;
- generated differentials: 1,500 HTML trees in each of four modes and 4,000
  XML documents produce no differential, and 3,000 XML trees round-trip;
- sanitizer fuzzing: 400 parser mutations, 400 pipeline runs, 600 XML
  mutations, 2,400 media mutations, 5,009 color inputs, and 2,000 Brotli
  mutations complete without findings;
- deep-page gates: 1,332 normal runs at depth 200,000 and 882 sanitizer runs at
  depth 10,000 complete without failure;
- `python3 tools/ci/check_suites.py` confirms a standalone suite and no new
  `RUN_TEST` line; all final-tree repository checks and normal PR CI pass.

## Still open

- property keys still encode symbols as strings;
- `%AsyncGeneratorPrototype%` and TypedArray iterator prototype integration
  remain incomplete;
- `RegExp String Iterator.return` remains tracked separately.
