# Same-agent structuredClone detaches transfers before serialization

**Done in Phase 642 (finding 642)** for same-agent transfer-listed mutable
ArrayBuffers. The list is converted as Web IDL sequence<object>, then HTML
validates kind and duplicate identities and reserves destination buffers.
The graph serializes without detaching sources or prematurely capturing
transferred bytes. Only after success are final bytes/resize slots moved,
in transfer-list order. Throwing getters, uncloneable graph values and
invalid/duplicate list entries no longer detach sources on their own.

Typed arrays/DataView share native backing identities with the transferred
buffers, preserve offsets and fixed/auto length, and ignore author-shadowed
`buffer` properties. Graph aliases/cycles, nested cloning, explicit GC,
unreachable/zero-length transfers, getter writes and resizing are covered.

The transfer phase is **sequential, not transactional**. A later detached
entry can fail after an earlier entry was successfully transferred. User
getter/iterator side effects are not rolled back. Four explicit assertions
follow pinned HTML where Node v22.22.3's early detached-buffer checks and
late-shrink deserialization differ; the other 64 checks agree with Node.
The saved base fails 50 of those 64, fixed engine passes all 68 checks.

## Files

`src/js/BuiltinsObject.cpp` (`CloneState`, reservation/finalization and
same-agent clone), `src/js/TypedArray.cpp`,
`include/litebird/js/TypedArray.hpp`,
`tests/suites/642-structured-clone-delayed-transfers.cpp`.

## Described in

[Phase 639](../phases/639-structured-clone-array-properties.md),
[finding 639](../findings/639-array-clones-copied-storage-instead-of-properties.md),
[Phase 642](../phases/642-structured-clone-delayed-transfers.md),
[finding 642](../findings/642-transfers-detached-before-the-graph-was-safe.md).

## Note

Closed for same-agent transfer ordering, not all structured clone semantics.
[Non-transferred resizable buffers](642-non-transferred-clone-buffers-lose-resizability.md)
are a distinct pre-existing byte-copy defect. Message transfer/ports, realms,
unsupported shared/immutable-transfer types and exception wording remain
separate. Phase 642 changes no message-packet wire format or transfer logic.
Pinned HTML and Web IDL links, Node disagreements, commands and complete
verification results are in Phase 642.
