# Finding 639: Array clones copied storage instead of properties

Same-agent `structuredClone` iterated the array's dense backing deque and
returned. Logical length could exceed that deque; trailing/all-hole arrays
therefore shrank. The loop did not visit mapped accessor indices, sparse
indices or enumerable named properties. It missed side effects and clone
errors in those properties and omitted named graph edges, including cycles.

The array branch now captures logical length without allocating every hole,
registers the empty clone in graph memory, snapshots enumerable own string
keys in standard order, then checks ownership and Gets/clones each value at
its turn. An earlier getter may delete a later key, but must not cause an
inherited fallback to be read. Enumeration is captured before getters;
newly created keys are not added and existing values are read when reached.

The key snapshot includes unusual author string names that the engine's
general own-key filter hides, but excludes actual symbols. The destination
uses native CreateDataProperty, restoring ordinary writable/enumerable/
configurable data attributes without calling inherited setters. Real arrays
are distinguished from the Arguments host representation. Array subclasses
become ordinary arrays without calling constructor/species hooks.

The independent Node v22.22.3 oracle passes 50 focused checks; the saved
base fails 43. The fixed plain engine and standalone suite pass all 50.

This fixes same-agent array property serialization, not the Phase 635
message-packet path or the general handling of every structured-clone type.
An independent transfer-order discrepancy found during the audit is
[explicitly open](../tasks/639-structured-clone-transfer-detaches-before-serialization.md):
source buffers detach before serialization, making failed serialization
observable and transferred views fail. It also reproduces on ordinary
objects on the saved base. No transfer implementation is changed here.

See [Phase 639](../phases/639-structured-clone-array-properties.md) for the
pinned HTML contract, reproduction and complete validation results.
