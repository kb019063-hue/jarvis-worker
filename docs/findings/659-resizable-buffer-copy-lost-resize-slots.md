# Finding 659: cloned resizable buffers lost their resize slots

The same-agent ArrayBuffer byte-copy branch created a fixed buffer from bytes
alone. For a source with `resizable === true`, it discarded the resizable flag
and `maxByteLength`, so the clone could not resize. The neutral message-packet
writer and reader repeated the same bytes-only copy and fixed-buffer creation.

Phase 659 carries the source's native `resizable` and `max_byte_length` slots
alongside the serialized bytes, and restores them when it creates the clone.
Views continue to point at the same cloned buffer; typed arrays and DataViews
retain fixed versus length-tracking windows. Buffer metadata and view backing
identity come from native slots, not script-visible constructor or `.buffer`
properties. Copies capture bytes and resize metadata when that ArrayBuffer is
serialized: earlier getter mutations are included, later ones are not.

The standalone 13-check direct suite agrees with Node v22.22.3, and the
MessageChannel packet round-trip passes, including clone resize behavior and
view aliases. The saved base failed nine resizable-dependent direct checks.
See [Phase 659](../phases/659-non-transferred-clone-buffers-preserve-resizability.md)
for the contract, reproduction and validation commands.

Other message transfer-list behavior, general transferable support and
unsupported structured-clone types remain separate.
