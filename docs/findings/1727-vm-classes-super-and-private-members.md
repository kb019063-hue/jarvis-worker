# Finding 1727: the bytecode VM refused classes, `super`/`[[HomeObject]]`, and private members

**Phase:** [1727](../phases/1727-vm-classes-super-and-private-members.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **Classes (`ClassDeclStmt` / `ClassExpr`) and derived construction were unsupported**: `BytecodeCompiler` rejected all class declarations/expressions, `SuperCallExpr`, `SuperMemberExpr`, and `uses_super` object-literal methods/accessors (`SUPER_REFUSES` in `verify_bytecode_agreement.py`), while `VM` had no `[[HomeObject]]` propagation, derived `this` TDZ/super-state tracking, caller-realm derived return finalization, or instance/static class field initialization.
2. **Private members (`#field`, `#method`, `get #x`/`set #x`, `#p in obj`) were refused**: `BytecodeCompiler` threw unsupported on private `MemberExpr` reads, writes, compound/logical/update/destructuring assignments, `PrivateInExpr`, and class private element declarations.
3. **Differential probes revealed two pre-existing tree-walker boundaries (left untouched in `JsEval.cpp`)**: `JsEval.cpp:1780` executes `prepare_function_env` (constructor parameter defaults) before `initialize_fields` (whereas Node runs `InitializeInstanceElements` first), and `JsEval.cpp:6260` (`eval_tagged_template`) only preserves receiver `this` for `MemberExpr` (without `private_name`) and `IndexExpr`, losing `this` on `super.tag\`...\`` (where the VM follows §13.3.11 and Node).

## What changed

Added `BytecodeFunction` class/super metadata, 26 class/super/private opcodes (`OpGetHomeObject`, `OpSuperBase`, `OpGetSuper`, `OpSuperGetRef`, `OpSuperSetRef`, `OpPackSuperRef`, `OpStorePackedSuper`, `OpSuperCall`, `OpInitClassFields`, `OpInitSuperState`, `OpNewPrivateName`, `OpCheckPrivateBase`, `OpGetPrivate`, `OpGetPrivateRef`, `OpSetPrivate`, `OpPackPrivateRef`, `OpStorePackedPrivate`, `OpHasPrivate`, `OpSetFunctionName`, `OpClassBuild`, `OpClassCheckStaticProto`, `OpClassDefineMethod`, `OpClassAddInstanceField`, `OpClassSetName`, `OpClassDefineStaticField`, `OpClassRunStaticBlock`), `BytecodeCompiler::compile_class` and `compile_field_initializer`, `VM::init_upvalue_or_local`, `VM::initialize_vm_fields`, `enter_bytecode_frame` class-constructor `new` check, `OpReturn` caller-realm derived constructor finalization, and `slots["home"]` installation in object-literal and class method/accessor opcodes (re-landing #1673 after #1698 reverted #1691 off `main`). Updated `bytecode_super_test.cpp`, `test_bytecode_probe.py`, and suites `1519`/`1593`; added suite `1727` and moved all `4` `SUPER_REFUSES` plus `67` witnesses into `AGREES` (`1345 -> 1416`).

## Differential result

- `make -j2 verify-bytecode`: **`1416/1416` agree, `2/2` still refused**, `0` failures (`+71` Phase 1727 witnesses including all `4` former `SUPER_REFUSES` entries; `bytecode_super_test` and `test_bytecode_probe.py --node` pass).
- `tests/suites/1727-vm-classes-super-and-private-members.cpp` passes alongside `1516`, `1519`, `1593`, `1603`, `1645`, and all `1432/1432` release engine suites (`2/3` split around pre-existing `websocket_handshake_security_and_secure_transport`), `114/114` `cross_origin_test`, `gc-oracle` (`901 -> 901`), `verify-gc-stress` (`3/3` + `31/31` + `678/678`), terminal safety (`10/10` + `6/6`), iterators (`34/34` + `34/34`), `js-conformance` (`1202/1203`), `dom-conformance` (`678/678`), `url-conformance` (`1188/1188`), `conformance` (`1973/1973`), `wpt` (`19863/20837`, `0` unlisted), and standalone ASan+UBSan+LSan (`detect_leaks=1` across `25` suites including `1516` and `1727` in two shards, `AGREES[-71:]`, `bytecode_super_test`, `cross_origin_test`, `test_bytecode_probe --node`, plus `detect_leaks=0` `verify_bytecode_agreement.py` `1416/1416`).

## Still open

Left outside this phase's scope:
- Direct `eval` inside functions, blocks, or destructuring `catch` (`2` remaining `REFUSES` entries in `verify_bytecode_agreement.py`, plus scripts with top-level `global_lexicals`).
- `with`, `for await...of`, generators/`async`/`yield`, `ImportCallExpr`, optional assignment/call targets, and `> 255`/`> 65535` bounds guards.
- Pre-existing `JsEval.cpp:1780` constructor parameter-default vs field-initialization ordering and `JsEval.cpp:6260` `eval_tagged_template` missing `super.tag` / `this.#tag` receiver binding.
