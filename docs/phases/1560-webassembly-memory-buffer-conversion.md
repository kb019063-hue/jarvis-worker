# Phase 1560: WebAssembly Memory buffers convert resizability

[Finding 1560](../findings/1560-the-memory-buffer-kept-its-owner.md).
What remains is [the WebAssembly task](../tasks/1368-webassembly-runs-since-phase-1368.md).

## What was wrong

`WebAssembly.Memory` exposed only a fixed external `ArrayBuffer`. There was no
`toResizableBuffer` or `toFixedLengthBuffer`, so the seven non-shared WPT
subtests for those methods were listed as `no-resizable-memory`. A memory's
buffer also had no way to distinguish a fixed buffer that must detach on grow
from a resizable buffer whose bytes must grow with the memory.

## What changed

- `src/js/BuiltinsWebAssembly.cpp` installs both methods on
  `WebAssembly.Memory.prototype`. They brand-check the receiver, preserve the
  cached buffer when its resizability already matches, and detach the old
  buffer when the bit changes. The resizable buffer's `maxByteLength` is the
  memory maximum in bytes (or the WebAssembly maximum when no maximum was
  declared).
- `src/js/TypedArray.cpp` and `include/litebird/js/TypedArray.hpp` carry the
  external buffer's resizability, maximum, owner and resize hook. A script
  cannot transfer or detach an external buffer. Resizing a memory-backed
  resizable buffer goes through the memory: whole-page growth is allowed,
  shrinking and non-page lengths are `RangeError`s, and the cached buffer keeps
  its identity.
- Growing a fixed memory buffer still detaches it and makes the next `buffer`
  read create a new one. Growing a resizable one grows the same buffer in
  place. The external owner is traced, so a retained buffer keeps its memory
  alive even after the page drops its `Memory` wrapper.

## How it was verified

```text
$ make suite SUITE=tests/suites/1560-webassembly-memory-buffer-conversion.cpp
one_suite: 1 suite(s) passed, each alone: webassembly_memory_buffer_conversion

$ make suite SUITE=tests/suites/1368-webassembly-runs-in-a-page.cpp
one_suite: 1 suite(s) passed, each alone: webassembly_runs_in_a_page

$ make wasm-conformance
WebAssembly specification: 27284/27292 commands pass in 87 scripts; 0 fail and are not listed
Web Platform Tests: 1226/1236 subtests pass in 46 files; 10 fail as listed, 0 fail and are not listed
```

The new suite covers both method brands and arities, both conversion
directions, cache identity, byte preservation, maximum length, page-multiple
and no-shrink refusals, transfer refusal, fixed and resizable growth, and a
retained buffer after its `Memory` wrapper is dropped. The WPT run's ten listed
failures are four shared-memory cases and six server-dependent cases; the
shared max-size case passes because `shared: true` is still ignored, not
because shared memory is implemented.

## What is still open

SIMD, actual shared memories and atomics, the later WebAssembly proposals,
streaming compilation, and a JIT remain open in the task above. No shared-memory
claim is made by this phase.
