# Non-transferred structuredClone buffers lose resizability

**Done in Phase 659 (finding 659).** The same-agent byte-copy branch made every
ArrayBuffer fixed from its bytes, dropping a resizable source's `resizable` and
`maxByteLength` slots. The neutral message-packet writer/reader had the same
bytes-only defect. Node v22.22.3 reports `true/12/4` for a cloned 4-byte buffer
with max 12; the base engine reported `false/4/4`.

Phase 659 preserves those native buffer slots in same-agent copies and neutral
packets, as well as bytes, aliases, fixed/length-tracking typed-array and
DataView windows, and view backing identity. It avoids author constructors and
shadowed `.buffer` reads. Serialization snapshots buffer bytes/metadata at the
buffer's graph turn: earlier getter changes are included; later ones are not.
Detached buffers and out-of-bounds views remain clone errors.

The standalone 13-check suite agrees with Node; its MessageChannel round-trip
also verifies packet resizability and view aliases. Plain and canonical
ASan/UBSan suite runs pass. Other packet transfer-list semantics are not
claimed fixed.

## Files

`src/js/BuiltinsObject.cpp`, `src/js/TypedArray.cpp`,
`include/litebird/js/TypedArray.hpp`, `src/js/JsOps.cpp`,
`include/litebird/js/JsOps.hpp`,
`tests/suites/659-non-transferred-clone-buffer-resizability.cpp`.

## Described in

[Phase 659](../phases/659-non-transferred-clone-buffers-preserve-resizability.md),
[finding 659](../findings/659-resizable-buffer-copy-lost-resize-slots.md),
WHATWG HTML `StructuredSerializeInternal` / `StructuredDeserialize`, pinned
at `30f7046075a1c19999caef3a52388f64d96acad7`.

## Note

This is the non-transferred copy defect. Phase 642 owns same-agent transfer
ordering; this task does not claim to close the rest of the message-packet
transfer-list or unsupported transferable work.
