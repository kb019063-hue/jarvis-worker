# Same-agent structuredClone detaches transfers before serialization

**Still open:** `structuredClone` calls `transfer_buffers` before serializing
the value graph. This eagerly detaches listed buffers. If serialization then
fails, Node leaves the source buffer attached, but Litebird has already
detached it. A typed view over a listed buffer also cannot be serialized:
the view's buffer is detached before its geometry/bytes are read.

HTML's `StructuredSerializeWithTransfer`, pinned at
[`30f7046075a1c19999caef3a52388f64d96acad7`](https://github.com/whatwg/html/blob/30f7046075a1c19999caef3a52388f64d96acad7/source),
explicitly reserves transfer-list entries in memory without transferring
them yet, so StructuredSerializeInternal can throw first. Transfer-data
capture and detachment follow successful serialization.

These fail on ordinary objects, independently of the array repair in
Phase 639. Node v22.22.3 versus both the Phase 639 base and fixed engine:

```js
var buffer = new ArrayBuffer(4), error;
try {
  structuredClone({bad: function () {}}, {transfer: [buffer]});
} catch (e) { error = e.name; }
console.log(error + '/' + buffer.byteLength);
// Node: DataCloneError/4. Litebird: DataCloneError/0.

var buffer = new ArrayBuffer(4), view = new Uint8Array(buffer);
view[0] = 7;
var copy = structuredClone({buffer: buffer, view: view}, {transfer: [buffer]});
// Node succeeds: copy.view.buffer === copy.buffer, copy.view[0] === 7,
// source buffer detached. Litebird throws DataCloneError.
```

## Files

`src/js/BuiltinsObject.cpp` (`transfer_buffers`, `CloneState`, byte-view clone
handling and the native `structuredClone` wrapper).

## Described in

[Phase 639](../phases/639-structured-clone-array-properties.md),
[finding 639](../findings/639-array-clones-copied-storage-instead-of-properties.md).

## Note

Keep transfer-list validation, graph serialization, transfer-data capture and
detachment in the HTML algorithm's order. Check getters mutating buffer bytes,
resizable buffers/views, duplicate/invalid transfer entries, abrupt completion
without premature detach, buffer/view sharing and cycles. The message-packet
transfer-list limitation is a separate task. Phase 639 deliberately leaves
this pre-existing transfer path unchanged, testing successful bare-buffer
array aliases but not asserting the failed view behavior as correct.
