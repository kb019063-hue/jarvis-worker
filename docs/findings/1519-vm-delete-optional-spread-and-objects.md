# Finding 1519: the bytecode VM lacked `delete`/`in`/`instanceof`, optional chaining, spread calls, rich object literals, and aligned global descriptors

**Phase:** [1519](../phases/1519-vm-delete-optional-spread-and-objects.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **`delete`, `in`, and `instanceof` were unimplemented**: The compiler refused ordinary `delete` (`UnaryExpr` threw unsupported), `in`, and `instanceof`, even though non-`super` `delete x.y` inside a method was mistaken for an uncompilable `super` check in `bytecode_super_test` and `delete` of globals vs. properties vs. lexical bindings lacked runtime parity.
2. **Optional chains and spread call/construct arguments threw unsupported**: `OptionalChainExpr`, `member->optional`, `idx_expr->optional`, `call->optional`, and `SpreadExpr` call or `new` arguments were refused, leaving receiver-preserving optional calls (`o?.m()` / `o.m?.()`), nullish short-circuiting before key/argument evaluation, and `> 255` spread argument lists to fall back.
3. **Rich object literals and `> 255` guards**: `ObjectLiteralExpr` accepted only plain data keys and spreads, refusing computed keys, shorthand/computed methods, getters/setters (`SetFunctionName`), and `{ __proto__: val }`, while adding constants before the `obj_lit->properties.size() > 255` check masked `"Large object literals (>255 properties)..."`.
4. **Top-level strictness, global `const`, and global descriptor splits**: `BytecodeCompiler::compile` did not propagate `Program::is_strict` onto top-level scripts, `m_vm.globals()` shadowed `m_global_object` / `m_global_env` for `var`s and implicit globals (skewing `Object.getOwnPropertyDescriptor(this, 'q')` and `delete this.u`), strict undeclared global writes did not throw `ReferenceError`, and global `const` reassignments bypassed `TypeError` (while marking `m_lexical_globals` read-only too early broke `const {a, b} = ...`). Also, `OpObjectSpread` popped `source` off `m_stack` before `copy_data_properties` (where an own enumerable getter could trigger GC) and held `target` by reference, and several VM opcode paths needed `frame = &m_frames.back()` refreshes after getter/setter/call re-entry.

## What changed

Added 13 VM opcodes (`OpInitConstGlobal`, `OpObjectDefineNamed`, `OpObjectDefineAccessor`, `OpObjectSetProto`, `OpToPropertyKey`, `OpIn`, `OpInstanceOf`, `OpDeleteProperty`, `OpDeleteIndex`, `OpDeleteGlobal`, `OpCallSpread`, `OpCallMethodSpread`, `OpConstructSpread`), compiler support for `delete`/`in`/`instanceof`, short-circuiting optional chains, spread calls/constructors, and rich object literals (keeping `uses_super` methods/accessors and `> 255` literals refused), top-level `Program::is_strict` and delayed `OpInitConstGlobal` emission, `m_global_object`-backed non-lexical globals with `lookup_fallback` support, `OpObjectSpread` stack-rooted `target`/`source` safety across getters, and `frame` refreshes across re-entrant JS calls.

## Differential result

- `make -j2 verify-bytecode`: **`1224/1224` agree, `6/6` still refused**, `0` failures (`+52` Phase 1519 witnesses; `python3 tools/conformance/test_bytecode_probe.py ./build/bytecode_probe --node` also passes).
- `tests/suites/1519-vm-delete-optional-spread-and-objects.cpp`, `tests/suites/1345-both-contexts-set-line-dashes.cpp`, and `tests/suites/1540-apply-and-call-throw-their-own-realms-typeerror.cpp` (plus `908`, `936`, `1485`, and 33 other VM/GC suites under `detect_leaks=0`) pass on the release build and when linked standalone against `build-asan` (`-fsanitize=address,undefined`) under `detect_leaks=1` (`0` leaks/errors across 1,500 GC-churning object/spread-call iterations and mid-spread getter collections).
- `make test` (`1341` engine suites + `114` cross-origin checks), `make -j2 js-conformance` (`1202/1203`), `make dom-conformance` (`678/678`), `make url-conformance` (`1188/1188`), `make conformance` (`1973/1973`), `make wpt` (`19612/20800` in `507` files, `0` unlisted), `make verify-gc-stress` (`31/31` JS, `678/678` DOM), `make gc-oracle` (`831 -> 831`), `make verify-bytecode-terminal-safety` (`10/10`), `make verify-js-error-terminal-safety` (`6/6`), `make verify-promise-iterators` (`34/34`), and `make verify-collection-iterators` (`34/34`) pass (with `verify-bytecode`, ASan JS/DOM/URL conformance, terminal safety, `gc-oracle`, and iterator verifiers also passing under `build-asan`).

## Remaining pre-existing VM gaps noted

Left outside this phase's scope:
- `void` (`727`), `uses_super` methods/accessors and `super` property access (`test_bytecode_probe.py`), `for...in` and lexical `for (let x of ...)`, destructuring assignment, direct `eval` in catch, labelled `break`/`continue` (`637`), strict NFE self-writes (`958`), `async`/generators, non-simple parameters, and `arguments`.
