# Finding 1799 — the clone of a shared buffer was an ordinary one

`structuredClone` of a `SharedArrayBuffer` came back as an `ArrayBuffer`.

Measured against Node v22.22.3 on 1 January 2027 (the same version the
repository's other measurements name):

```
Object.prototype.toString.call(structuredClone(new SharedArrayBuffer(4)))
// Node v22.22.3: "[object SharedArrayBuffer]"
// the engine:     "[object ArrayBuffer]"
```

The type across the boundary was wrong, and everything that follows from the
type was wrong with it: `clone instanceof SharedArrayBuffer` was false,
`Object.getPrototypeOf(clone) === SharedArrayBuffer.prototype` was false, and
the clone answered `ArrayBuffer.prototype`'s methods where it should have
answered `SharedArrayBuffer.prototype`'s. A `Uint8Array` over a shared buffer
came back over an ordinary buffer, so `clone.buffer` was an `ArrayBuffer` too.

## Where the flag was lost

Phase 1376 made `SharedArrayBuffer` — the type, the prototype, the brand that
parts it from an `ArrayBuffer` in both directions — and left the clone alone.
There were two clone paths, and neither carried the brand:

- **The in-process clone** (`src/js/BuiltinsObject.cpp`'s `structured_clone`,
  which the global `structuredClone` calls) read the source's bytes and its
  fixed/resizable metadata through `buffer_view_info`, and built the copy with
  `array_buffer_from_bytes`. That maker makes an ordinary buffer, so an
  ordinary buffer was what came back.
- **The message packet** (`src/js/JsOps.cpp`'s `JsStructuredClone`, written by
  `js_write_structured_clone` and read by `js_read_structured_clone`, which
  `postMessage`, `Worker`, `ServiceWorker` and IndexedDB all use) had a
  `Kind::ArrayBuffer` node with the length, the bytes and the resizable pair,
  and no place for the flag. Its reader built the buffer with
  `array_buffer_from_bytes` as well, so a shared buffer crossed a message as
  an ordinary one.

`BufferViewInfo`, which both paths read the source through, carried the
buffer's `resizable` and `max_byte_length` and not its `shared`.

## The fix (Phase 1799)

The flag is on `ArrayBufferData` (Phase 1376 put it there), so the brand was
in the engine all along; what was missing was a way to carry it across a
clone. `BufferViewInfo` now answers `shared` beside `resizable`, the packet's
node has a `shared` flag beside its `resizable` one, and both readers build a
`SharedArrayBuffer` when the flag is set.

## What is still open

- **The bytes are copied, not aliased.** Node v22.22.3 gives the clone the
  *same* shared memory: a write through one view is seen through the other.
  The engine's clone carries the bytes across in the node, as an ordinary
  `ArrayBuffer`'s do, so its clone is a copy with the shared brand. That is
  the engine's standing position and not a new gap: Phase 1376 wrote down
  that "nothing is actually shared" here, that this engine's agents are one
  thread and its `Worker` is an event loop under the same interpreter, and
  that what the type buys today is the API and the brand. The aliasing is the
  part of the standard that waits for real Workers.
- **A shared buffer was transferable.** The transfer list holds
  `ArrayBuffer`s; a `SharedArrayBuffer` is not one, and Node v22.22.3
  refuses one as an invalid value ("Found invalid value in transferList.").
  The engine's `array_buffer_is_transferable` did not say so: measured on
  the tree without Phase 1799, `structuredClone(sab, {transfer: [sab]})`
  **succeeded** — the clone came back as an ordinary `[object ArrayBuffer]`
  with the bytes, and the source was detached (`sab.byteLength` 0). Phase
  1799 fixed it with the rest, because a clone that is a shared buffer must
  be refused the way a shared buffer made with `new` is.
