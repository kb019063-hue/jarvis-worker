# Finding 1560: the memory buffer kept its owner

- **Phase:** [1560](../phases/1560-webassembly-memory-buffer-conversion.md)
- **Suite:** `tests/suites/1560-webassembly-memory-buffer-conversion.cpp`; `make wasm-conformance`
- **Date:** 2026-12-22

## What was found

A WebAssembly memory's `buffer` was an external fixed `ArrayBuffer`, and the
memory had no operation to change that fixed/resizable state. Adding only a
new JavaScript object would have been wrong in two directions: the old buffer
had to be detached when the state changed, and a resizable buffer had to grow
with the memory rather than becoming an unrelated copy.

The ownership question matters as well as the byte count. The resize hook
points at the memory, so the buffer must keep the memory's owner reachable;
otherwise dropping the page's `Memory` wrapper while retaining the buffer could
leave a dangling hook.

## What changed

The external `ArrayBuffer` now records its resizability, maximum, owner and
optional resize hook. `toResizableBuffer` and `toFixedLengthBuffer` convert the
cached buffer and detach the previous one only when the state changes. The hook
performs whole-page, non-shrinking memory growth; fixed buffers retain the
old detach-on-grow path. The owner is traced from the buffer.

## Verification

The focused suite passes, including a garbage collection followed by resizing
a retained buffer. `make wasm-conformance` passes 27,284/27,292 specification
commands and 1,226/1,236 WPT subtests, with ten listed failures and no
unlisted failure. Shared memory remains unimplemented; its max-size test passes
only because the `shared` descriptor flag is ignored.
