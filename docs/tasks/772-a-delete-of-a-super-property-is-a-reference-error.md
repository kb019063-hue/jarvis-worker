# A `delete` of a super property is a ReferenceError

**A `delete` of a super property is a ReferenceError, since Phase 772** ([`docs/phases/772-a-delete-of-a-super-property-is-a-reference-error.md`](docs/phases/772-a-delete-of-a-super-property-is-a-reference-error.md), [finding 772](docs/findings/772-a-super-reference-has-no-delete.md)): §13.5.1.1 step 2 throws a ReferenceError for a SuperReference, in sloppy code too, and a `super` whose base is null gives a ReferenceError rather than a TypeError. Phase 815 corrects Phase 772’s original order claim: the computed-key expression **is** evaluated and its abrupt completion propagates, but its result is not converted to a property key. A super property is not an ordinary property with a `[[Delete]]` that can answer `false`: it has none. The engine's `delete` asked only whether the operand was a `Member` or an `Index`, and a super property is a third node kind (`SuperMember`), so it fell through to the ordinary path and answered `true`:

```
class A { m(){ delete super.x; } }  new A().m()
                        Node ReferenceError,  engine ran, answered true
class B extends null { m(){ delete super.x; } }
                        Node ReferenceError,  engine TypeError
class C { m(){ delete super[k]; } }   // k's toString throws
                        Node ReferenceError,  engine Test262Error
```

The third shows that the original engine converted the key when it should not. Phase 772 added a `SuperMember` branch; Phase 815 corrected it to evaluate a computed key expression first without coercing its result. What does not move: every other `delete` keeps its answer (`delete o.a` is `true`, `delete o` on a binding is `false`, a non-configurable property is a TypeError in strict code), and `super.x` still reads, writes and calls normally.

**Phase 815:** independent Node 22.22.3 checks exposed a regression in Phases 772 and 793: `delete super[null.boom]` must propagate `TypeError`, and `delete super[(n++, key)]` increments `n` once, although `key.toString` must not run. The interpreter now evaluates the expression before rejecting deletion; the bytecode compiler compiles and discards that expression before `OpDeleteSuper`. The previous phase-793 suite constructed opcodes by hand and did not invoke the compiler, contrary to its write-up; the new compiler test extracts real method bodies from parsed classes, compiles them and runs the generated chunks. `verify-bytecode` tracks four end-to-end class/object method examples as refusals because whole classes/method literals are still unsupported by the bytecode compiler. The interpreter obtains `this` before evaluating the key: test262's uninitialized-derived-constructor case requires that order, though Node 22.22.3 runs the key instead. **Still open:** a true whole-script VM differential for these methods once class and object-method compilation is supported, including uninitialized-`this` ordering; the isolated method-body test is not that differential.

## Files

`src/js/JsEval.cpp` (`case JsTokenType::Delete`), `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`

## Described in

ECMA-262 §13.5.1.1 (`UnaryExpression : delete UnaryExpression`), §13.3.7 (a SuperReference and its `GetThisValue`), §10.2.1 (a super property has no `[[Delete]]`); `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`

## Note

**Four failures with four messages were one rule.** Read one at a time they were "no exception was thrown", "got a TypeError", "got a Test262Error"; read as the directory they were §13.5.1.1 step 2. The `Test262Error` was the one that named the order: the engine had already converted the computed key.

## Struck in Phase 1225

`make verify-done-rows` asks this row's question of the engine — `THROW ReferenceError` — and that is
Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1225-rows-done-again.md), [finding](../findings/1225-rows-done-again.md)).
