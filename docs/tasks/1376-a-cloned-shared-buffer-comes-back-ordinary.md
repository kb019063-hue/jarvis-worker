# `structuredClone` of a `SharedArrayBuffer` gives back an `ArrayBuffer`

Found by Phase 1376 ([phase](../phases/1376-a-buffer-under-two-names.md)), which
made the type. The clone itself predates it and has no place for the flag: the
writer emits a `JsStructuredClone::Kind::ArrayBuffer` node that carries the
length, the bytes and the resizable pair, and the reader builds a fresh
`ArrayBufferData` with `shared` false, so

```js
Object.prototype.toString.call(structuredClone(new SharedArrayBuffer(4)))
// "[object ArrayBuffer]"
```

and a `Uint8Array` over one comes back over an ordinary buffer too. That is
the wrong type across the boundary, not the wrong bytes: the clone is a copy of
the memory rather than a second name for it, which is exactly what
`SharedArrayBuffer` exists not to be.

The node needs a `shared` flag beside `resizable`/`max_byte_length`, the writer
needs to read it off the buffer it is serializing, and the reader has to build
the buffer as shared — with `%SharedArrayBuffer.prototype%` and the
`SharedArrayBuffer` brand its methods check. `postMessage`'s packet reader goes
through the same node and wants the same flag, so the two are one change.

**Done in Phase 1799**: the clone of a shared buffer is a `SharedArrayBuffer`
— the right prototype, the right brand, `SharedArrayBuffer.prototype`'s own
methods accepting it and `ArrayBuffer.prototype`'s refusing it — in both clone
paths, the in-process one `structuredClone` uses and the message packet
`postMessage` carries. The transfer list refuses a shared buffer, as it must
([phase](../phases/1799-a-cloned-shared-buffer-keeps-its-brand.md),
[finding](../findings/1799-the-clone-of-a-shared-buffer-was-an-ordinary-one.md)).

**Still open:** the clone's bytes are a copy and not the same shared memory,
which Node v22 gives it. Phase 1376 wrote down that nothing is actually
shared in this engine — its agents are one thread and its `Worker` is an
event loop under the same interpreter — so the aliasing is the part that waits
for real Workers.

## Files

`src/js/JsOps.cpp` (`JsStructuredClone`'s writer and reader),
`include/litebird/js/JsOps.hpp` (the node), `src/js/TypedArray.cpp`
(`array_buffer_of`/`shared_buffer_of` and whatever the reader needs to make a
shared buffer), `src/js/BuiltinsObject.cpp` (the in-process clone the global
`structuredClone` calls, which is a second path and needed the same flag)

## Described in

HTML §2.7.7 (`StructuredSerializeInternal` step 12, an ArrayBuffer's
`[[ArrayBufferData]]` and whether it is shared); `structuredClone` of a
`SharedArrayBuffer` in Node v22 — a shared buffer, not a copy.
