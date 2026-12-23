# WebAssembly 2.0 runs, without SIMD and without what came after it

**WebAssembly 2.0 without SIMD** since Phase 1368
([phase](../phases/1368-webassembly-modules-are-decoded-validated-and-run.md),
[finding](../findings/1368-a-page-that-asked-for-webassembly-got-a-referenceerror.md)):
a module is decoded, validated and turned into an internal code in one pass, and
an interpreter runs it; the JavaScript interface and the streaming functions are
there. `make wasm-conformance` passes 27,284 of 27,292 commands of the
specification's own scripts and 1,095 of 1,128 subtests of web-platform-tests.

**Still open**, each a piece of work that can land alone:

- **SIMD** (`v128` and its instructions). A compiler told to use it makes a module
  this engine refuses. A cell of the interpreter's stack is 64 bits, so a vector
  takes two; `simd/` of the specification's suite is the measure.
- **Threads**: shared memories, atomics, a `Module` posted to a worker
  (`structuredClone` refuses one today, and Node's does not). It needs a memory
  that never moves, and the bytes are a vector which does.
- **The proposals of 3.0**: tail calls, exceptions with `WebAssembly.Tag`,
  typed function references and garbage collection, several memories, 64-bit
  memories.
- **`Memory.prototype.toResizableBuffer` and `toFixedLengthBuffer`** (7 subtests).
- **A `Response` whose body is read once.** `text()`, `arrayBuffer()` and the
  streaming functions answer as often as they are asked, there is no
  `bodyUsed`, `blob()` or `body` (8 subtests here, and any page that checks).
- **Compiling while it loads, and faster code.** The streaming functions read the
  whole body first. There is no JIT; the phase has the figures.

## Files

`src/wasm/WasmModule.cpp`, `src/wasm/WasmInstance.cpp`,
`include/litebird/wasm/Wasm.hpp`, `include/litebird/wasm/WasmOps.hpp`,
`src/js/BuiltinsWebAssembly.cpp`; `src/net/Fetch.cpp` for the `Response`

## Described in

[Phase 1368](../phases/1368-webassembly-modules-are-decoded-validated-and-run.md),
`tests/wasm-spec/README.md`, `tests/wpt-wasm/README.md`; the WebAssembly Core
Specification and its JavaScript and Web interfaces

## Note

`python3 tools/conformance/run_wasm_spec.py --filter NAME` runs one script and
`--engine node` runs it under Node. A new proposal's scripts are converted with
`tools/conformance/wasm_spec_convert.mjs`.
