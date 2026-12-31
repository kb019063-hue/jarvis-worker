# Phase 1596: JSON.stringify walks its value, not the native stack

Phase 1573's remainder — the writer of the three JSON walks still on
the native stack
([task](../tasks/1573-json-parses-a-million-levels-of-nesting.md),
[finding 1596](../findings/1596-json-stringify-was-bounded-by-the-native-stack.md),
[Phase 1573](1573-json-parses-a-million-levels-of-nesting.md)).

## What was wrong

`JsonWriter::write_value` (`src/js/BuiltinsJson.cpp`) recursed once per
level and refused when the native stack ran out
(`stack_is_exhausted()` at its head). Measured on the claim base
(`786f5e22`): 10,000 nested arrays write 20,001 characters, 12,361 is
the deepest that writes, and at 12,362 the answer is
`RangeError: Value is nested too deeply to serialise` — where a JSON
text nests as deeply as it is long, Chromium 158 writes 100,000 levels
(Phase 1573's bracket count: 200,000 characters, 2,000,000 at a
million; with the nest's leaf digit, 200,001 and 2,000,001), and the
readers Phase 1573 put on frame vectors parse the million. Node
v22.22.3 refuses earlier still (its writer recurses too); the row's
measure is the browser's, as Phase 1573 set it. Two costs hid beside
the recursion: the circular check scanned the ancestor vector linearly
(quadratic at depth), and the indent was a string copied and grown per
level (quadratic at depth again).

## The fix

All in `JsonWriter` (`src/js/BuiltinsJson.cpp`), the parsers' shape:
one loop over an explicit stack of frames — array length and index,
object key list and index, depth as a count.

- `prepare()` decides each node at its head, in the walk's own order
  (`toJSON`, replacer function, raw-JSON spread, wrapper unwrapping,
  BigInt refusal), answering scalar text, no JSON form, or container.
  No buffer per member is needed: every container writes something, so
  "this member writes nothing" is settled at the head, where `[]` and
  `{}` are already decided.
- `enter_container()` opens a container (circular check against a hash
  set of the ancestors still open, `IsArray`, the length read — `> 0`
  guarded as the replacer list's read is — or the key snapshot) and
  pushes its frame; an empty array closes at once, as before.
- The depth guard is gone: the walk is bounded by the heap, not the
  native stack. Indentation is written from the depth count.

## Evidence

- Suite 1573
  (`tests/suites/1573-json-parses-a-million-levels-of-nesting.cpp`)
  gains eight writer lines: 100,000 and 1,000,000 nested arrays
  (`200001` / `2000001` characters), 100,000 nested objects, replacer
  function and replacer array at that depth, indented output at 2,000
  levels (4,008,001 characters by the spec's own arithmetic, the same
  on the base), a circular reference under a 50,000-deep nest
  (`TypeError`), and a 200,000-level round trip back through the
  parser. On the claim base the deep lines refuse with the RangeError
  above (12,361 the deepest taken, probed on the base binary).
- A 64-answer differential battery against the base binary (scalars,
  wrappers, BigInt and its `toJSON`, replacer function and array,
  every space spelling, proxies including a revoked one, raw JSON,
  getters and key order, holes, circular and shared references) is
  byte-identical before and after, except the one case the guard used
  to answer first: a circle at 20,001 levels now reads its `TypeError`
  instead of the depth refusal.
- Round trip at the million: stringify, parse, count the depth back
  — 1,000,000, leaf intact.
- `make test`: **1363 engine suites + 114 cross-origin checks**, all
  passing.

## Still open

Nothing of this task. The reviver walk stays recursive, as Phase 1573
measured both engines refusing it at the same few thousand levels;
not reopened here.
