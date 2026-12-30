# WebAssembly multiple memories

**Phase 1687** implements WebAssembly 3.0 multiple memories (`multi-memory`),
one of the open 3.0 items in `ROADMAP.md` row 41 and
`docs/tasks/1368-webassembly-runs-since-phase-1368.md`.

## What was wrong

Every layer of the WebAssembly implementation assumed a module had at most one
linear memory:

1. **`include/litebird/wasm/Wasm.hpp` & `src/wasm/WasmModule.cpp`** —
   `WasmModule` stored `std::optional<WasmLimits> memory` and `uint32_t
   memory_imports = 0`. A second imported or defined memory failed validation
   with `multiple memories`. In the code reader, `read_memarg` checked `align >=
   32` before stripping bit 6 (`0x40`), so any load or store with an explicit
   `memidx` (even `memidx = 0` written with flag `0x40`) failed with `alignment
   must not be larger than natural`. `memory.size`, `memory.grow`,
   `memory.init`, and `memory.fill` rejected any non-zero memory index byte
   (`zero byte expected`), `memory.copy` rejected non-zero destination or source
   bytes, and active data segments with flag `2` (explicit `memidx` before the
   offset expression) were rejected as `unknown data segment flags`.
2. **`include/litebird/wasm/WasmOps.hpp` & `src/wasm/WasmInstance.cpp`** —
   `WasmInstance` carried a single `MemoryBacking*`, `uint8_t* mem_base`, and
   `size_t mem_bytes`, with one `grow` callback. Neither scalar loads/stores nor
   bulk memory operations could address a memory slot above `0`, and active data
   initialization always wrote to memory `0`.
3. **`src/js/BuiltinsWebAssembly.cpp`** — `InstanceState` traced a single
   `JsValue memory_obj`, `MemoryState` tracked a single `WasmInstance*` list
   without slot indices, and `instantiate_module` took only the first memory
   import and created at most one `WebAssembly.Memory` export.

On `WebAssembly/spec`'s 41 multi-memory scripts (`912` commands), clean `main`
passed `52` and failed `860`.

## What changed

- **Binary decoding & validation (`include/litebird/wasm/Wasm.hpp`,
  `src/wasm/WasmModule.cpp`)** — `WasmModule` now keeps `std::vector<WasmLimits>
  imported_memories` and `std::vector<WasmLimits> memories`, enforcing the
  specification's `kMaxMemories = 100000` ceiling across `imported + defined`
  memories (`too many memories`). `read_memarg` checks `(align_flags & ~0x40u)
  >= 32`, reads `u32 memidx` when bit 6 (`0x40`) is set (keeping overlong zero
  `align_flags` rejected when bit 6 is clear, as 2.0/3.0 binary encoding
  requires), and validates `memidx < total_memories()`. `memory.size`,
  `memory.grow`, `memory.init`, `memory.fill`, `memory.copy` (`dst, src`), and
  active data segments with flag `2` read and validate their `u32` memory
  indices.
- **Zero-overhead memory-0 fast path + indexed opcodes
  (`include/litebird/wasm/WasmOps.hpp`, `src/wasm/WasmInstance.cpp`)** —
  `WasmInstance` keeps `uint8_t* mem_base` and `size_t mem_bytes` directly on
  the struct for every existing `Op::*Load*` / `Op::*Store*` instruction when
  `memidx == 0`, so single-memory modules execute the identical instruction
  stream and pointer checks they ran before. When `memidx != 0`, `WasmModule`
  emits dedicated `Op::I32LoadM` .. `Op::F64StoreM` opcodes that index
  `inst->memories[memidx]`. `MemorySize`, `MemoryGrow`, `MemoryFill`,
  `MemoryInit`, and `MemoryCopy` carry explicit `memidx` (or `dst_mem`,
  `src_mem`) immediates; cross-memory `memory.copy` copies through
  `std::memmove` across distinct or aliased slots. Growing any slot refreshes
  every `MemorySlot` on the instance that shares the same `MemoryBacking*` (as
  well as `mem_base` / `mem_bytes` when slot `0` shares it), so an imported
  `WebAssembly.Memory` aliased into two slots stays coherent across both Wasm
  `memory.grow` and host `Memory.prototype.grow`.
- **JS reflection, buffer conversion & GC tracing
  (`src/js/BuiltinsWebAssembly.cpp`)** — `instantiate_module` validates limits
  for every imported memory in declaration order, creates distinct
  `WebAssembly.Memory` wrappers for defined memories (reusing the imported JS
  object when re-exported, and returning the identical `Memory` object when one
  slot is exported under two names), detaches fixed-length `ArrayBuffer`s only
  on the grown `Memory` while preserving `toResizableBuffer()` views, and traces
  all `std::vector<JsValue> memory_objs` from `InstanceState` while keeping
  `(WasmInstance*, uint32_t)` back-references in `MemoryState`. Structured
  cloning of multi-memory `WebAssembly.Module` objects works automatically
  through the raw-bytes clone path from Phase 1658.
- **Conformance corpus (`tools/conformance/wasm_spec_convert.mjs`,
  `tools/conformance/run_wasm_spec.py`, `tests/wasm-spec/multi-memory.json.gz`,
  `tests/wasm-spec/expected-failures.txt`)** — Vendored all 41 scripts (`912`
  commands) from `WebAssembly/spec` `test/core/multi-memory/` at `7296ef2a49`
  (21 December 2026), assembled with `watr` `5.13.11` under the `"multi-memory/"`
  key prefix, added a duplicate-key assertion in `run_wasm_spec.py`, and listed
  the 5 superseded Wasm 2.0 two-memory `assert_invalid` lines (`imports.wast`
  487, 491, 495; `memory.wast` 10, 11) in `expected-failures.txt`.

## How it was verified

- **`make wasm-conformance`**:
  - `multi-memory.json.gz`: **912 / 912 (100.0%)** commands pass across 41
    scripts (`52 / 912` on `main`), matching Node v22.22.3 (`912 / 912`).
  - All specification suites combined (`core.json.gz` + `tail-call.json.gz` +
    `multi-memory.json.gz`): **28,299 / 28,312** commands pass across 130
    scripts, 0 unlisted failures (vs Node v22.22.3 `28,295 / 28,312`).
  - `tests/wpt-wasm`: **1,226 / 1,236** subtests pass across 46 files; 10 listed
    failures, 0 unlisted.
- **Chromium 158 & Node v22 differential check
  (`tests/computed/1687-multi-memory-cases.{html,js}`)** — `tools/watch/try.sh`
  against `HeadlessChrome/158.0.8127.0`: **32 lines; differ from the browser:
  `main` 27, with it 0; mended 27, LOST 0**; `diff -u` against Node v22.22.3 is
  empty (`32 / 32` identical).
- **Unit & sanitizer checks (`tests/suites/1687-webassembly-multiple-memories.cpp`)** —
  `make suite SUITE=tests/suites/1687-webassembly-multiple-memories.cpp` passes
  all 35 assertions; under an ASan+UBSan `build-asan/litebird` build, all
  `912 / 912` `multi-memory.json.gz` commands, all `1,226 / 1,236` `wpt-wasm`
  subtests, and both `gc()` dropped-`Instance` / dropped-`Memory` lifetime
  probes pass with zero sanitizer findings.
- **Memory-0 hot-loop benchmark (`docs/rules/gone-wrong-measuring.md`)** — 7
  interleaved rounds of 80,000,000 memory-0 load/store bytes (`I32Load_S` +
  `I32Load_L` + `I32Store`, `gc()` before timing) against two identical `main`
  copies: `main-a` median `302.35 ms`, `main-b` median `307.26 ms`, Phase 1687
  median `299.03 ms` (within `main`-vs-`main` noise; zero overhead).

## What is still open

- **64-bit memories (`memory64`)**, **SIMD (`v128`)**, **threads and shared
  memories**, **exceptions (`WebAssembly.Tag`)**, **typed function references
  and GC**, and **streaming/JIT compilation** in
  `docs/tasks/1368-webassembly-runs-since-phase-1368.md`.
