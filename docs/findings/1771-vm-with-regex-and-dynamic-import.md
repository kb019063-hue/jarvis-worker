# Finding 1771: the bytecode VM refused `with` statements, regex literals, and dynamic `import()`

**Phase:** [1771](../phases/1771-vm-with-regex-and-dynamic-import.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **`WithStmt` was unsupported in `BytecodeCompiler` and `VM`**: dynamic object-environment lookup (`has` + `Symbol.unscopables` filtering + `WithBaseObject` receiver binding, `Proxy` `has` trap sequencing, strict/sloppy assignment & `delete`, `var` hoisting past `with`, intervening-only lookup past closer lexical/NFE/param/closure bindings, and statement completion settling) had no compiler state or VM opcodes, and seven existing suites (`727`, `1312`, `1466`, `1485`, `1519`, `1593`, `1727`) relied on `"with ({}) {}"` as a compiler refusal sentinel.
2. **`RegexLiteralExpr` was refused**: regex literals could not compile in bytecode even though `js_regexp_create` already existed for runtime evaluation, preventing fresh per-evaluation `RegExp` creation and `lastIndex` isolation in loops.
3. **`ImportCallExpr` was refused and `VM` lacked `ScriptOrModule` referrer plumbing**: `BytecodeCompiler` threw on `import(...)`, and `VM` neither held an interpreter hook (`m_interpreter`) nor propagated `ScriptOrModuleRecord` across compiled closure creation and call-frame activation/unwinding.

## What changed

Added `9` opcodes (`OpRegExp`, `OpToString`, `OpImportCall`, `OpToObject`, `OpResolveWithRead`, `OpResolveWithCall`, `OpResolveWithRef`, `OpSetPropertyWith`, `OpDeleteWith`) with disassembly support in `src/js/Bytecode.cpp`; tracked lexical `with_depth`, `WithScope`, `inherit_withs`, `intervening_withs`, and `is_self_name`-before-`resolve_upvalue` static resolution in `BytecodeCompiler`; exposed GC-rooted `js_with_has_binding`, `push_script_or_module`/`pop_script_or_module`, and `finish_dynamic_import{,_with}` in `JsEval.cpp`/`JsInterpreter.cpp`; and implemented all `9` opcodes plus `CallFrame::pushed_script_scope` lifetime management and standalone `m_interpreter == nullptr` fallback in `VM.cpp`. Updated suites `727`, `1312`, `1466`, `1485`, `1519`, `1593`, and `1727`, added `48` witnesses in `tools/conformance/verify_bytecode_agreement.py` (`1416 -> 1464` agreeing, `2` remaining refused), and added `tests/suites/1771-vm-with-regex-and-dynamic-import.cpp`.

## Differential result

- `make -j$(nproc) verify-bytecode`: **`1464/1464` agree, `2/2` still refused**, `0` failures (`+48` Phase 1771 witnesses; `bytecode_super_test` and `test_bytecode_probe.py --node` pass).
- `python3 tools/conformance/verify_with_statement.py --binary build/litebird` (`19/19`) and `python3 tools/conformance/verify_regexp.py --binary build/litebird` (`588/588` + `112/112` ES2025 spec) pass.
- `tests/suites/1771-vm-with-regex-and-dynamic-import.cpp` passes alongside all `1465/1465` release engine suites (`114/114` `cross_origin_test`, `gc-oracle`, `verify-gc-stress`, terminal safety, iterators, `js-conformance`, `dom-conformance`, `check-suites`) and standalone ASan+UBSan+LSan (`detect_leaks=1` across `27` VM/related suites including `1771`, `AGREES[-48:]`, `bytecode_super_test`, `test_bytecode_probe --node`, `verify_with_statement.py`, `verify_regexp.py --fuzz-count 200 --skip-node`, plus `detect_leaks=0` `verify_bytecode_agreement.py` `1464/1464`).

## Still open

Left outside this phase's scope:
- Direct `eval` inside functions, blocks, `with`, or destructuring `catch` (`2` remaining `REFUSES` entries in `verify_bytecode_agreement.py`, plus scripts with top-level `global_lexicals`).
- `for await...of`, generators/`async`/`yield`, optional assignment/call targets, and `> 255`/`> 65535` bounds guards (`257` nested `with` statements in one function intentionally hit `"Too many local variables in scope (>256)"` before `"Too many nested 'with' scopes (>255)"`).
