# WebAssembly 2.0 runs, without SIMD and without what came after it

**WebAssembly 2.0 without SIMD** since Phase 1368
([phase](../phases/1368-webassembly-modules-are-decoded-validated-and-run.md),
[finding](../findings/1368-a-page-that-asked-for-webassembly-got-a-referenceerror.md)):
a module is decoded, validated and turned into an internal code in one pass, and
an interpreter runs it; the JavaScript interface and the streaming functions are
there. `make wasm-conformance` passes 28,299 of 28,312 commands across 130
scripts of the specification's own suites and 1,226 of 1,236 subtests of
web-platform-tests.

**Phase 1560** ([phase](../phases/1560-webassembly-memory-buffer-conversion.md),
[finding](../findings/1560-the-memory-buffer-kept-its-owner.md)): the two
`Memory.prototype` buffer conversion methods now change the cached external
`ArrayBuffer` without copying or losing its bytes. The seven non-shared WPT
subtests pass, and `make wasm-conformance` reports **1,226 of 1,236** subtests,
with four shared-memory and six server-dependent failures still listed. The
shared-memory max-size subtest also passes because `shared: true` is still
ignored; that is not shared-memory support.

**Still open**, each a piece of work that can land alone:

- **SIMD** (`v128` and its instructions). A compiler told to use it makes a module
  this engine refuses. A cell of the interpreter's stack is 64 bits, so a vector
  takes two; `simd/` of the specification's suite is the measure.
- **Threads**: shared memories, atomics. It needs a memory that never moves,
  and the bytes are a vector which does. **A `Module` now posts to a worker**
  ([Phase 1658](../phases/1658-a-webassembly-module-crosses-a-realm.md),
  [finding](../findings/1658-two-clone-paths-and-one-refusal.md)): the
  structured clone carries compiled code by sharing it, in both clone paths —
  `structuredClone` and the `postMessage` packet — so a worker instantiates the
  page's module without recompiling the bytes. `Memory`, `Table` and `Global`
  stay refused, which is the part that belongs to this row.
- **The proposals of 3.0**: exceptions with `WebAssembly.Tag`, typed function
  references and garbage collection, 64-bit memories.
  **Tail calls landed in Phase 1606**
  ([phase](../phases/1606-webassembly-tail-calls.md),
  [finding](../findings/1606-a-tail-call-pushed-the-frame-it-could-have-reused.md)):
  `return_call` and `return_call_indirect` validate against the function's own
  results and reuse the frame, so 100,000 calls deep is constant stack; the
  proposal's own two scripts are vendored and run (108 commands, all passing),
  and `call` 100,000 deep still overflows, which is the measurement that says
  the tail call is what saved the stack.
  **Multiple memories landed in Phase 1687**
  ([phase](../phases/1687-webassembly-multiple-memories.md),
  [finding](../findings/1687-one-slot-where-memories-belonged.md)):
  modules import, define, and export up to 100,000 memories, loads/stores
  decode memarg bit 6 (`0x40`) with zero overhead on memory 0, bulk memory
  operations (`memory.{size,grow,init,copy,fill}`) and active data segments
  address any memory index (including aliased imports across slots), and all 41
  multi-memory scripts of `WebAssembly/spec` (`multi-memory.json.gz`, 912
  commands) pass alongside Chromium 158 and Node v22.22.3.
- **Compiling while it loads, and faster code.** The streaming functions read the
  whole body first. There is no JIT; the phase has the figures.

## Files

`src/wasm/WasmModule.cpp`, `src/wasm/WasmInstance.cpp`,
`include/litebird/wasm/Wasm.hpp`, `include/litebird/wasm/WasmOps.hpp`,
`src/js/BuiltinsWebAssembly.cpp`, `src/js/TypedArray.cpp`,
`include/litebird/js/TypedArray.hpp`,
`tests/suites/1560-webassembly-memory-buffer-conversion.cpp`,
`tests/suites/1606-webassembly-tail-calls.cpp`,
`tests/suites/1687-webassembly-multiple-memories.cpp`

## Described in

[Phase 1368](../phases/1368-webassembly-modules-are-decoded-validated-and-run.md),
[Phase 1560](../phases/1560-webassembly-memory-buffer-conversion.md),
[Phase 1606](../phases/1606-webassembly-tail-calls.md),
[Phase 1687](../phases/1687-webassembly-multiple-memories.md),
`tests/wasm-spec/README.md`, `tests/wpt-wasm/README.md`; the WebAssembly Core
Specification and its JavaScript and Web interfaces

## Note

`python3 tools/conformance/run_wasm_spec.py --filter NAME` runs one script and
`--engine node` runs it under Node. A new proposal's scripts are converted with
`tools/conformance/wasm_spec_convert.mjs`.
