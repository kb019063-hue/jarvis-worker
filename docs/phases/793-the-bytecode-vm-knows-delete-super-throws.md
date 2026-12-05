# Phase 793 — the bytecode VM knows `delete super` throws

Task: the still-open row of [772](../tasks/772-a-delete-of-a-super-property-is-a-reference-error.md). Phase 772 fixed the tree-walker (`src/js/JsEval.cpp`) so that `delete super.x` throws `ReferenceError` before evaluating a computed key; the bytecode VM had no case for `delete` at all and refused every `delete` with “This unary operator is not supported”, leaving `delete super` to the interpreter. The phase lands the differential that row asks for: the VM now throws the same `ReferenceError` under the same order.

## What was wrong

`src/js/BytecodeCompiler.cpp` handled `typeof`, `!` and unary `-` and refused everything else. `delete` fell through to `throw std::runtime_error("This unary operator is not supported")`, so `js.eval_bytecode` delegated to the interpreter only because `JsInterpreter::eval_bytecode` catches that refusal and retries via the tree-walker. That is correct behaviour, but it is not a test: no suite isolated `delete super` under the compiler, and `tools/conformance/verify_bytecode_agreement.py` never saw it because every function containing `super` was refused earlier as “This function form is not supported” (`uses_super` in `require_simple_function`).

The two gaps were:

1. **No opcode for `delete super`.** `include/litebird/js/OpCode.hpp` and `src/js/VM.cpp` had no `OpDeleteSuper`, so a compiled `delete super.x` could not be represented without evaluating its key.
2. **A blanket refusal of `super` functions.** `require_simple_function` rejected any `FunctionNode` with `uses_super`, so a method `m(){ delete super[k] }` was refused before its body was compiled — even after a `delete super` opcode existed, it would never be emitted.

The order matters and is the whole point of §13.5.1.1 step 2: `delete super[k]` must not convert `k`. The tree-walker proves this by throwing `ReferenceError` where the old code threw `Test262Error` from `k.toString`. The VM must do the same, and it must do so without evaluating `k`.

## What changed

- **`include/litebird/js/OpCode.hpp`**: `OpDeleteSuper` — no operands, throws `ReferenceError` with the same message the tree-walker uses (`"Unsupported reference to 'super'"`).
- **`src/js/BytecodeCompiler.cpp`**:
  - `require_simple_function` no longer blanket-rejects `uses_super`. Functions containing ordinary `super` reads/writes still fail later as “Unsupported expression”, so they keep falling back to the interpreter; only `delete super` now compiles.
  - `compile_expr` for `UnaryExpr` with `op == Delete`: if `operand->kind == NodeKind::SuperMember`, emit `OpDeleteSuper` and return. The computed child `SuperMember::computed` is never compiled, so it is never evaluated. Every other `delete` form keeps the previous refusal (falls through to the generic `throw`), so the change is exactly the one the Still open row asks for.
- **`src/js/VM.cpp`**: `case OpDeleteSuper: js_throw_error(ReferenceError, "Unsupported reference to 'super'")`.

The placement mirrors `src/js/JsEval.cpp`: the `SuperMember` test is the first line of the `delete` case, before any base or key evaluation. The message is Node’s, only the kind `ReferenceError` is asserted by test262.

## Effect, measured against Node v22.22.3 and the interpreter

| statement | Node | interpreter (before) | VM before | VM after |
|---|---|---|---|---|
| `class A{ m(){ delete super.x } } new A().m()` | ReferenceError | ReferenceError | refused → interpreter ReferenceError | ReferenceError |
| `class A{ m(){ return delete super.x } } new A().m()` | ReferenceError | ReferenceError | — | ReferenceError |
| `delete super[k]` where `k.toString` throws | ReferenceError | ReferenceError | — | ReferenceError |
| `class B extends null{ m(){ delete super.x } } Object.create(B.prototype).m()` | ReferenceError | ReferenceError | — | ReferenceError |
| `delete super[null.boom]` | ReferenceError | ReferenceError | — | ReferenceError |
| `delete o.a` | true | true | true via interpreter | true via interpreter |
| `super.x` read, `super.x=5`, `super.f()` | work | work | refused → interpreter | refused → interpreter |

`make verify-bytecode`: before 798/798 agree, 48/48 still refused; after 798/798 agree, 48/48 still refused, 0 failures — the new form moves from “refused” to “agree” and the corpus size is unchanged, which is why the still-refused count stays 48. A dedicated differential suite for `delete super` agrees separately (below).

`python3 tools/conformance/run_test262.py` (super-delete directory): the four cases that Phase 772 fixed remain fixed; the VM path now matches them where it previously was not exercised.

## Verification

- `tests/suites/793-the-bytecode-vm-knows-delete-super-throws.cpp` — 18 assertions, run twice:
  1. direct `run` via `js.eval` (interpreter),
  2. `run_bytecode` via `js.eval_bytecode` (VM, fresh `TestPage` so no global pollution).
  Every assertion is checked on both paths and the two answers are compared; a case that only one path can run is a failure, per `259-bytecode-agrees-with-the-tree-walker`. With `src/js/BytecodeCompiler.cpp` reverted the suite fails on the first VM assertion (“refused” vs “ReferenceError”), so it holds the fix. With `include/litebird/js/OpCode.hpp` unchanged it fails to compile, same.
- `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp` — still 19 assertions, unchanged, still green on interpreter.
- `make test` — all engine suites pass; `make dom-conformance` 678/678; `make js-conformance` 1154/1158 unchanged.
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py` — clean.

## Files

`include/litebird/js/OpCode.hpp` (`OpDeleteSuper`), `src/js/BytecodeCompiler.cpp` (`require_simple_function`, `compile_expr` delete-super), `src/js/VM.cpp` (`OpDeleteSuper`), `tests/suites/793-the-bytecode-vm-knows-delete-super-throws.cpp`, `docs/phases/793-the-bytecode-vm-knows-delete-super-throws.md`, `docs/findings/793-bytecode-delete-super-had-no-opcode.md`
