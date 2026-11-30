# Same-agent structuredClone arrays lose length and own properties

**Done in Phase 639 (finding 639)** for same-agent Array exotic property
serialization. The old code copied the dense deque and returned, losing
trailing/sparse length, mapped/accessor indices, named properties and their
graph edges. Phase 635 repaired the separate neutral message-packet path.

Phase 639 captures full logical length and enumerable own string keys,
then checks ownership and reads/clones values in order. Named/sparse keys,
getter effects and failures, holes versus own undefined, graph aliases and
cycles are preserved. Native CreateDataProperty restores ordinary data
attributes without calling prototype setters. Unusual author string names
are retained; symbol keys are not read. Real arrays are distinguished from
Arguments, and subclass constructor/species hooks are not called.

The 50-check standalone suite agrees with Node v22.22.3. The saved base
fails 43 checks. Successful bare-buffer transfer aliases and non-transferred
byte-view aliases are covered. An independent pre-existing transfer-order
bug, also reproduced on ordinary objects, is
[explicitly tracked separately](639-structured-clone-transfer-detaches-before-serialization.md):
failed serialization prematurely detaches buffers and transferred views
cannot be serialized. The array change does not alter transfer mechanics.

## Files

`src/js/BuiltinsObject.cpp` (`clone_array_keys`, same-agent `structured_clone`
array branch), `tests/suites/639-structured-clone-array-properties.cpp`.

## Described in

Phase 635's packet/same-agent comparison;
[Phase 639](../phases/639-structured-clone-array-properties.md),
[finding 639](../findings/639-array-clones-copied-storage-instead-of-properties.md).

## Note

Closed for the array-property defect, not all structured-clone types.
Transfer-list ordering, the message-packet transfer limitation and DOM realm
behavior remain separate. No expected answers or shared metrics were changed.
