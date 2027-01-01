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

## Files

`src/js/JsOps.cpp` (`JsStructuredClone`'s writer and reader),
`include/litebird/js/JsOps.hpp` (the node), `src/js/TypedArray.cpp`
(`array_buffer_of`/`shared_buffer_of` and whatever the reader needs to make a
shared buffer)

## Described in

HTML §2.7.7 (`StructuredSerializeInternal` step 12, an ArrayBuffer's
`[[ArrayBufferData]]` and whether it is shared); `structuredClone` of a
`SharedArrayBuffer` in Node v22 — a shared buffer, not a copy.
