# WebAssembly tail calls reuse the frame

**Phase 1606** adds `return_call` and `return_call_indirect`, the tail-call
proposal's two instructions. ROADMAP.md row 41 lists them among "the proposals
of 3.0" that were open; the task file names them first among them.

## What was wrong

Nothing in `src/wasm/` knew opcode `0x12` or `0x13`: the validator's `switch`
over the instruction stream fell through to "unknown opcode", so a module built
by any compiler that emits tail calls — the functional-language toolchains, and
LLVM's `tailcc` calling convention — failed to compile at all. `WebAssembly.validate`
said `false` and `new WebAssembly.Module` threw a `CompileError`, for a module
whose only unusual feature is that a `call` is not followed by a `return`.

## What changed

- **`src/wasm/WasmModule.cpp`** — the two opcodes decoded and validated.
  `return_call x` reads the function index, requires the callee's *results* to
  be the function's own results as types (not merely as a count), pops the
  callee's parameters, checks the results the way `return` does, and marks the
  rest of the block unreachable. `return_call_indirect y` is the same with the
  table and type indices and the `i32` index operand, and with
  `call_indirect`'s table-of-funcref rule.
- **`src/wasm/WasmInstance.cpp`** — one path for both. The arguments are moved
  down to the frame's base, the frame is popped and `enter` pushes the callee's
  frame into the slot it just freed, so the depth does not grow. A tail call
  into a **host** (JS) function cannot be entered that way: the function is
  called with its arguments already where the caller expects them, and the frame
  is popped as `return` does. That is the path a module that tail-calls an
  imported JS function takes, and it is what the suite's `host` row measures.
- **`tests/wasm-spec/tail-call.json.gz`** — the proposal's own two scripts
  (`return_call.wast`, `return_call_indirect.wast` of `WebAssembly/tail-call` at
  `a6003d06ae`), converted by `tools/conformance/wasm_spec_convert.mjs` with the
  feature argument this phase added to it (`tail_call`), 108 commands with the
  11 text-format tests left out. `run_wasm_spec.py` gained `--suites` and runs
  both files, so `make wasm-conformance` measures them.
- **`tests/suites/1606-webassembly-tail-calls.cpp`** — 17 recorded answers, from
  `tests/computed/1606-tail-call-cases.js`, which Node v22.22.3 answers itself.

## How it was verified

- **`make wasm-conformance`: 27,392 of 27,400 commands in 89 scripts, 0
  unlisted failures.** The 108 tail-call commands pass in the engine, and Node
  passes the same 108 — the two agree on every command.
- The numbers that matter for the change, all four measured in both engines:
  `return_call` 2,000,000 deep answers `2000000`; `return_call_indirect`
  2,000,000 deep answers `7`; a tail call into a JS import answers `42`; and
  plain `call` 2,000,000 deep **overflows** (`RangeError: Maximum call stack
  size exceeded`) in both. The third and fourth are the interesting ones: the
  host path is where a frame is not reused but popped, and the plain `call` is
  the control that says the depth saved is the tail call's doing.
- **The suite is red first**: with the opcodes removed, the module does not
  compile, the script's promise chain stops, and the count assertion fails.
- **web-platform-tests** of the JavaScript interface: 1,226 of 1,236 subtests,
  the 10 listed with reasons — unchanged, as it should be: this is an
  instruction-set addition, not an interface one.
- `make -j2 test`: all suites pass (the new one included).

## What is still open

- **The three compile-error messages are this engine's words.** V8 says
  `return_call: tail call type error @+34` where this says "the callee's results
  are not the function's @+34", and `not enough arguments on the stack for
  return_call (need 1, got 0)` where this says the same without the counts. The
  class, the refusal and the byte offset agree; the words do not.
- **`return_call_ref`** (the typed-function-references proposal's third tail
  call) waits for that proposal.
- The rest of the task file stands: SIMD, threads/shared memory, exceptions,
  GC, several memories, 64-bit memories, compiling while it loads.
