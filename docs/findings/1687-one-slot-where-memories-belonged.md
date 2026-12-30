# One slot where memories belonged

**Finding 1687** — replacing `std::optional<WasmLimits> memory` with a vector was
the small part; the real traps were aliased backing pointers across slots,
keeping memory 0 off an indirection, and an assembler bug in `wabt` 1.0.39.

## What I expected

That multiple memories would mostly be mechanical: turn `WasmModule::memory`
into a `std::vector<WasmLimits>`, read an optional `u32` when memarg bit 6
(`0x40`) is set, and pass a slot index to `memory.size`, `memory.grow`,
`memory.init`, `memory.copy`, and `memory.fill`.

## What it was

Four places would have gone wrong under a mechanical edit:

**1. One `WebAssembly.Memory` imported twice shares one `std::vector<uint8_t>`.**
A module can import `("env", "m0")` and `("env", "m1")` and receive the *same*
JS `WebAssembly.Memory` object for both. When Wasm executes `(memory.grow $m1 1)`
or a host import calls `shared.grow(1)`, `MemoryBacking::bytes` reallocates. If
only slot `1`'s cached `{base, bytes}` pair is refreshed, the very next load or
store through slot `0` reads freed memory. Refreshing every `MemorySlot` on the
instance whose `backing` pointer equals the grown backing — and updating flat
`mem_base` / `mem_bytes` whenever slot `0` matches — makes both Wasm and host
growth safe under ASan.

**2. Indexing `inst->memories[0]` on every load would tax every 2.0 module.**
The interpreter's fused `I32Load_S`, `I32Load_L`, and `I32Store` super-opcodes
run against `inst->mem_base` and `inst->mem_bytes` directly on `WasmInstance`.
Keeping those two fields synchronized with slot `0` and emitting dedicated
`Op::*LoadM` / `Op::*StoreM` opcodes only when `memidx != 0` left existing code
generation untouched: across 7 interleaved 80-MB rounds against two identical
`main` builds (`302.35 ms` and `307.26 ms` medians), Phase 1687 measured
`299.03 ms`.

**3. `wabt` 1.0.39 miscompiles multi-memory active data segments.**
When converting `data.wast` with `wabt` 1.0.39 (`multi_memory: true`), modules
with `(data (memory 1) (i32.const 0) ...)` came out with segment flag `0x02`
followed immediately by `0x41 0x00 0x0b`, omitting the `memidx` LEB128 that flag
`0x02` promises; both Node and Litebird rejected the truncated binary. Switching
multi-memory conversion in `tools/conformance/wasm_spec_convert.mjs` to `watr`
5.13.11 produced spec-conformant binaries where all 912 commands pass in both
Node v22.22.3 and Litebird.

**4. `WebAssembly/spec` holds four multi-memory scripts the proposal repo did not,
and one shares a filename with 2.0.**
`WebAssembly/spec`'s `test/core/multi-memory/` (at `7296ef2a49`) has 41 `.wast`
files (`912` commands) against `WebAssembly/multi-memory`'s 37 (`823`), adding
`memory-multi.wast`, `memory_grow.wast`, `memory_size_import.wast`, and
`store2.wast`. Because `core.json.gz` already has `memory_grow.wast`, loading
bare filenames into one `expected-failures.txt` namespace would make the two
indistinguishable; prefixing keys as `multi-memory/<file>` and asserting unique
script keys in `run_wasm_spec.py` prevented silent collisions.

## What the probes were worth

- `tools/watch/try.sh tests/computed/1687-multi-memory-cases` against
  `HeadlessChrome/158.0.8127.0` (`main 27, with it 0; mended 27, LOST 0`) caught
  a NUL-offset test bug in our own `structuredClone` probe on the first run and
  confirmed exact agreement across Chromium 158, Node v22.22.3, and Litebird on
  all 32 lines (including `toResizableBuffer()` non-detachment on a grown third
  memory and `structuredClone` of a 3-memory `WebAssembly.Module`).
- Running `multi-memory.json.gz` (`912 / 912`), `tests/wpt-wasm` (`1,226 /
  1,236`), and dropped-`Instance` / dropped-`Memory` `gc()` probes under an
  ASan+UBSan `litebird` build caught zero memory errors.

## What is still open

- 64-bit memories (`memory64`), SIMD, threads and shared memories, exceptions,
  typed function references and GC, and streaming/JIT compilation.
