# A `delete` of a super property is a ReferenceError

**A `delete` of a super property is a ReferenceError, since Phase 772** ([`docs/phases/772-a-delete-of-a-super-property-is-a-reference-error.md`](docs/phases/772-a-delete-of-a-super-property-is-a-reference-error.md), [finding 772](docs/findings/772-a-super-reference-has-no-delete.md)): §13.5.1.1 step 2 throws a ReferenceError for a SuperReference, in sloppy code too, and steps 1–2 put that throw **before** the operand does anything — so `delete super[k]` does not convert `k`, and a `super` whose base is null gives a ReferenceError rather than a TypeError. A super property is not an ordinary property with a `[[Delete]]` that can answer `false`: it has none. The engine's `delete` asked only whether the operand was a `Member` or an `Index`, and a super property is a third node kind (`SuperMember`), so it fell through to the ordinary path and answered `true`:

```
class A { m(){ delete super.x; } }  new A().m()
                        Node ReferenceError,  engine ran, answered true
class B extends null { m(){ delete super.x; } }
                        Node ReferenceError,  engine TypeError
class C { m(){ delete super[k]; } }   // k's toString throws
                        Node ReferenceError,  engine Test262Error
```

The third is the one that shows the *order* was wrong and not only the exception kind: the engine converted the key, so a program could observe it. The fix is a branch at the top of `case JsTokenType::Delete` in `src/js/JsEval.cpp` on `NodeKind::SuperMember`, before any operand work — the whole of steps 1 and 2, because a super reference is written only as `super.x` or `super[k]` and both parse to that kind. What does not move: every other `delete` keeps its answer (`delete o.a` is `true`, `delete o` on a binding is `false`, a non-configurable property is a TypeError in strict code), and `super.x` still reads, writes and calls normally.

**Still open:** the bytecode VM was not given a `delete super.x` case of its own — test262 and `make js-conformance` both exercise it, and nothing differed, but no suite isolates it under the compiler; a differential case belongs with whoever next touches the compiler's unary operators.

## Files

`src/js/JsEval.cpp` (`case JsTokenType::Delete`), `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`

## Described in

ECMA-262 §13.5.1.1 (`UnaryExpression : delete UnaryExpression`), §13.3.7 (a SuperReference and its `GetThisValue`), §10.2.1 (a super property has no `[[Delete]]`); `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`

## Note

**Four failures with four messages were one rule.** Read one at a time they were "no exception was thrown", "got a TypeError", "got a Test262Error"; read as the directory they were §13.5.1.1 step 2. The `Test262Error` was the one that named the order: the engine had already converted the computed key.
