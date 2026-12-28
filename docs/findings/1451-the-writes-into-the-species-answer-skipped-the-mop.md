# Finding 1451: the writes into the species answer skipped the MOP

**Date:** 2026-12-27
**Phase:** [`1451`](../phases/1451-the-species-answer-and-the-tag-answer-through-the-traps.md)

Phase 1416's survey read the built-ins' *questions* — IsArray, the
LengthOfArrayLike+Get walks — and fixed those. The fixes left one side of the
MOP unmeasured: the *writes*. Every array method that builds its answer
through ArraySpeciesCreate fills it with CreateDataPropertyOrThrow, and the
engine's helper for that had a fast path keyed on `cell && cell->is_array` —
a test of the cell, the same test the proxy cell happens to pass, because a
proxy cell is made array-shaped enough for the storage to hang off it. The
fill wrote the proxy's storage and the traps never heard about it.

The hang made the defect impossible to miss: `splice` over a proxy whose
length claims 2^53 + 2 with a species answer whose defineProperty trap throws
never came back — 20.5 million `has` calls before the probe's timeout. The
walk is *supposed* to die at the third place, on the trap's throw. A storage
write cannot throw, so a walk that cannot stop is a walk that is not talking
to the traps.

Two lessons, one per half of the bug:

- **The observable is the log, not the value.** The splice answer came out
  right (`[0, 1]` — the storage write put the values where `[[Get]]` could
  find them), so every value-level test passed and the defect lived only in
  the trap sequence. The `property-traps-order-with-species` pin is five
  entries long because the spec numbers the internal methods
  (`CreateDataPropertyOrThrow` → `[[DefineOwnProperty]]` alone, then
  `Set(A, "length")` → `[[Set]]`, then the fall-through's own descriptor
  consult and define) — and the engine's fill asked a descriptor consult
  where the spec asks nothing, which is exactly the kind of difference only
  a trap log can see.
- **A fast path must answer "is this the engine's own array", not "does this
  cell look like an array".** The correct gate is `js_value_is_proxy` (or,
  as the fix has it, routing the proxy to the descriptor path with Throw on,
  where the falsish sentence is the trap's own). The same gate in `object_tag`
  — IsArray, the unwrapping question — turned one test into five, because
  `Object.prototype.toString`, `Array.prototype.toString`'s non-callable-join
  branch, and the revoked pair all stand on that one question.

Measured: +5 test262 in the eight touched directories, 0 lost, `language/`
±0; the suite's four hand mutations all killed; 1,246 suites.
