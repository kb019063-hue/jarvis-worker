# Non-transferred structuredClone buffers lose resizability

**Still open:** the same-agent byte-copy branch of `structured_clone`
constructs an ArrayBuffer from bytes alone, fixing its size and dropping the
source's resizable/maxByteLength slots. The neutral message-packet copy path
needs an independent audit too; this task does not assert its correctness.
Phase 642 repairs transfer-listed buffers, not this independent copy path.

Node v22.22.3 versus both base `530f1f3` and Phase 642's fixed engine:

```js
var b = new ArrayBuffer(4, {maxByteLength: 12});
var v = new Uint8Array(b);
new Uint8Array(b)[0] = 7;
var c = structuredClone([b, v]);
console.log(c[0].resizable + '/' + c[0].maxByteLength + '/' +
            c[0].byteLength + '/' + (c[1].buffer === c[0]));
// Node: true/12/4/true. Both engine versions: false/4/4/true.
```

The pinned HTML algorithm has distinct ArrayBuffer and ResizableArrayBuffer
records and restores [[ArrayBufferMaxByteLength]] for the latter. Do not fix
only the exposed getter: preserve resize behavior, bytes, fixed versus auto
view slots, native backing-buffer identity and graph aliases. Audit copy
snapshot timing when later getters resize or mutate the source, failures
from detached/out-of-bounds views, and buffer/view subclasses/prototype hooks.

## Files

`src/js/BuiltinsObject.cpp` (byte-copy branch),
`src/js/TypedArray.cpp`, `include/litebird/js/TypedArray.hpp`;
`src/js/JsOps.cpp` and its clone packet declarations if the independent
message-path audit demonstrates the same defect.

## Described in

[Phase 642](../phases/642-structured-clone-delayed-transfers.md),
[finding 642](../findings/642-transfers-detached-before-the-graph-was-safe.md),
WHATWG HTML StructuredSerializeInternal / StructuredDeserialize at
`30f7046075a1c19999caef3a52388f64d96acad7`.

## Note

Keep this separate from completed transfer detachment ordering. Use both
independent Node probes and a pinned standard; Node 22 has known differences
in transfer/late-resize cases, explicitly listed in Phase 642. Restore slots
without author-visible constructor or backing-buffer property reads.
