# Phase 1799: a cloned shared buffer keeps its brand

[Finding 1799](../findings/1799-the-clone-of-a-shared-buffer-was-an-ordinary-one.md).
The task is finished:
[1376-a-cloned-shared-buffer-comes-back-ordinary](../tasks/1376-a-cloned-shared-buffer-comes-back-ordinary.md).

## What was wrong

`structuredClone` of a `SharedArrayBuffer` came back as an `ArrayBuffer`.
Node v22.22.3 answers `"[object SharedArrayBuffer]"`; the engine answered
`"[object ArrayBuffer]"`, so the clone had the ordinary prototype, was not an
instance of `SharedArrayBuffer`, and answered `ArrayBuffer.prototype`'s
methods where it should have answered `SharedArrayBuffer.prototype`'s.

There were two clone paths and both lost the brand:

- the **in-process** one, `src/js/BuiltinsObject.cpp`'s `structured_clone`,
  which the global `structuredClone` calls. It read the source's bytes and its
  fixed/resizable metadata through `buffer_view_info` and built the copy with
  `array_buffer_from_bytes`, which makes an ordinary buffer;
- the **message packet**, `src/js/JsOps.cpp`'s `JsStructuredClone`. Its
  `Kind::ArrayBuffer` node carried the length, the bytes and the resizable
  pair, and had no place for the flag; its reader built the buffer with
  `array_buffer_from_bytes` too. `postMessage`, `Worker`, `ServiceWorker` and
  IndexedDB all read that packet.

The brand was in the engine all along — Phase 1376 put `shared` on
`ArrayBufferData`, and `allocate_buffer_object` reads it to choose the
prototype. What was missing was a way to carry it across a clone:
`BufferViewInfo`, which both paths read the source through, carried
`resizable` and `max_byte_length` and not `shared`.

## What changed

- **`BufferViewInfo::shared`** (`include/litebird/js/TypedArray.hpp`,
  `src/js/TypedArray.cpp`'s `buffer_view_info`): the buffer's brand, for a
  buffer, a view and a `DataView` alike. It sits beside `resizable`, which
  comes from the same place.
- **`shared_array_buffer_from_bytes`** (`src/js/TypedArray.cpp`, declared in
  `include/litebird/js/TypedArray.hpp`): the maker of a shared buffer from
  bytes, beside `array_buffer_from_bytes`. It is the same copy with
  `shared` set, and `allocate_buffer_object` reads that flag to give the
  object `%SharedArrayBuffer.prototype%`.
- **The packet's node** (`include/litebird/js/JsOps.hpp`): a `shared` flag
  beside `resizable`. The writer (`src/js/JsOps.cpp`) sets it from
  `info.shared`; the reader builds a `SharedArrayBuffer` for a node that has
  it and an `ArrayBuffer` for a node that does not.
- **The in-process clone** (`src/js/BuiltinsObject.cpp`'s
  `structured_clone`): the same choice, on the path the global
  `structuredClone` takes.

Two paths, one flag, and one maker of a shared buffer for both of them.

## The transfer list

The transfer list holds `ArrayBuffer`s. A `SharedArrayBuffer` is not one,
and Node v22.22.3 refuses one as an invalid value — `DataCloneError`,
"Found invalid value in transferList." The engine's
`array_buffer_is_transferable` did not say so, and a shared buffer could be
moved and detached.

That is fixed here, with the rest, and not in passing: a clone that is a
shared buffer has to be refused by a transfer list the way a shared buffer
made with `new` is. `array_buffer_is_transferable` now refuses a shared
buffer (`src/js/TypedArray.cpp`), and both transfer-list readers —
`src/js/BuiltinsObject.cpp`'s `reserve_transfer_buffers` and `src/js/JsOps.cpp`'s
writer — name it as an invalid value rather than an unsupported type, which
is Node's own order.

## Measured

The new suite,
`tests/suites/1799-a-cloned-shared-buffer-keeps-its-brand.cpp`, holds seven
blocks, and every answer in it is Node v22.22.3's, measured on 1 January
2027 with the same code:

1. the clone's type and prototype (`[object SharedArrayBuffer]`, an instance
   of `SharedArrayBuffer` and not of `ArrayBuffer`, `%SharedArrayBuffer.
   prototype%`, a different object from the source, the length, the maximum
   and the growable flag);
2. the brand both ways — every `ArrayBuffer.prototype` accessor and method
   refusing the clone with a `TypeError`, `SharedArrayBuffer.prototype.slice`
   giving back a shared buffer, `grow` refusing a buffer that is not
   growable;
3. a view over a shared buffer and a `DataView` over one, both cloning to
   views over a shared buffer, the bytes carried across, and one buffer
   reached twice cloning to one buffer;
4. the growable form keeping its growable form — growing, not shrinking, and
   not past the maximum it was made with;
5. an ordinary `ArrayBuffer` unchanged, with its fixed/resizable metadata;
6. the transfer list refusing a shared buffer with Node's own words
   (`DataCloneError`, "Found invalid value in transferList."), the source left
   attached, and an ordinary buffer still moving;
7. the message packet: the far end of a `MessageChannel` receives
   `[object SharedArrayBuffer]`, with the view's buffer shared as well.

A second suite of this phase,
`tests/suites/1799-a-shared-buffer-crosses-into-a-worker.cpp`, holds the
cross-realm case: the packet is read in the realm that receives it, so the
brand has to survive the crossing and the prototype the buffer answers
`instanceof` against has to be the receiving realm's own. A `Worker` that
receives a shared buffer answers `[object SharedArrayBuffer]`, `true` for
`instanceof SharedArrayBuffer`, the source's byte length, and `true` for
`Object.getPrototypeOf(buffer) === SharedArrayBuffer.prototype` — the same
`[object SharedArrayBuffer]` a `new SharedArrayBuffer(1)` gives in that
realm.

Before the change, the same code answers "[object ArrayBuffer]" for the
clone, and the packet answers "[object ArrayBuffer]" too. The suite fails on
its first assertion without the change, and the packet's answer was measured
separately: with the two readers reverted it is
`"[object ArrayBuffer]|false|4|[object ArrayBuffer]|2"`.

The transfer list was measured the same way, against the tree without this
phase: `structuredClone(sab, {transfer: [sab]})` **succeeded** there — the
clone came back as an ordinary `[object ArrayBuffer]` with the bytes, and the
source was detached (`sab.byteLength` 0). Node refuses it.

`make STRETCHES=2 test-in-stretches` passes every suite — 1,492 with this
one added — and the 114 cross-origin checks. With the default three
processes, stretch 2 dies at `websocket_handshake_security_and_secure_transport`
in a glibc robust-mutex assertion (`pthread_mutex_lock.c:450`) or a
`std::system_error: Invalid argument` from a thread it could not create: the
same machine, the same suite, the same crash on `origin/main` with this
phase's sources taken out (measured twice each, and the suite passes alone
both times). It is the sandbox's two cores and 3.9 GB, not the tree.

`make conformance` 1973/1973, `make js-conformance` 1203/1203,
`make dom-conformance` 678/678, `make url-conformance` 1188/1188,
`make xml-conformance` 1718/1718, `make wpt` 20328/20856 (528 listed, 0
unlisted), `make diff-trees` 0 differ in all four of its variants, and
`make diff-xml` 0 differ over 4,000 documents with 3,000 round trips the
same. `check-suites`, `check_docs` and `check-numbers` pass.
`make fuzz` and the sanitizer build are CI's: they want more memory than
this sandbox has.

## What is still open

- **The clone's bytes are a copy, not the same shared memory.** Node v22.22.3
  gives the clone the *same* shared memory: a write through one view is seen
  through the other. The engine carries the bytes across in the node, as an
  ordinary `ArrayBuffer`'s do, so its clone is a copy with the shared brand.
  This is the engine's standing position rather than a new gap — Phase 1376
  wrote down that "nothing is actually shared" here, that this engine's
  agents are one thread and its `Worker` is an event loop under the same
  interpreter, and that what the type buys today is the API and the brand.
  The aliasing is the part of the standard that waits for real Workers.
- **`Atomics` is still absent**, the other half of the type, and a row of its
  own: `docs/tasks/1376-atomics-does-not-exist.md`.
