# Phase 772 — a `delete` of a super property is a ReferenceError

Task: no row in the table covered it. This phase took the defect its own
measurement found (finding 772) and opened row
[772](../tasks/772-a-delete-of-a-super-property-is-a-reference-error.md) for it.
No open pull request had the files when it began.

§13.5.1.1 (`UnaryExpression : delete UnaryExpression`) reads

```
1. Let exprRef be ? Evaluation of UnaryExpression.
2. If exprRef is a SuperReference, throw a ReferenceError exception.
...
```

Step 2 is unusual twice over. A super property is not an ordinary property
whose `[[Delete]]` can answer `false` — it is a reference kind the language
refuses to delete at all, and it throws in **sloppy** code too, where every
other `delete` is an answer rather than a throw. And the throw comes before
the operand does anything: no `ToPropertyKey`, no evaluation of a computed
key, no base check.

The engine had no case for it:

```
class A { m(){ delete super.x; } }  new A().m()
                        Node ReferenceError,  engine ran, answered true
class B extends null { m(){ delete super.x; } }
                        Node ReferenceError,  engine TypeError
class C { m(){ delete super[k]; } }   // k's toString throws
                        Node ReferenceError,  engine Test262Error
```

The third is the one that proves the *order* is wrong and not merely the
exception kind: the engine evaluated the key, so a program could observe it.

## What was wrong

`src/js/JsEval.cpp`, `case JsTokenType::Delete` handled `Member` and `Index`
by evaluating the object and calling `delete_property`. A super property is a
**different node kind**, `NodeKind::SuperMember`, and the interpreter already
had a separate `eval_super_member` for reading one — but `delete` did not ask
which kind it had been given, so `delete super.x` fell through to the ordinary
member path and deleted (or failed to delete) an ordinary property.

Nothing caught it because `delete super.x` is rarely written and test262's four
cases for it are the only tests that exercise it. They were four of the 248
failing cases in the whole suite, and the four were read as four separate
"expected ReferenceError but got TypeError/Test262Error/Test262Error/no throw"
messages until the directory was looked at as a set.

## What changed

One branch in `src/js/JsEval.cpp`, at the top of the `delete` case, before any
operand work:

```cpp
if (operand->kind == NodeKind::SuperMember) {
    js_throw_error(JsErrorKind::ReferenceError, "Unsupported reference to 'super'");
}
```

Placing it first is the whole of steps 1 and 2: the operand is *not* evaluated,
so a computed key is not converted and a `null` base is not reached. The
message is node's, which no test262 case constrains; the *kind* is what the
four tests assert.

The `NodeKind::SuperMember` test is deliberately on the operand as parsed and
not on the evaluated reference, because the engine has no reference values —
`delete` works from the node. That is enough here: `super.x` and `super[k]` are
the only two ways to write a SuperReference, and both are `SuperMember`.

## Effect, measured against Node v22.22.3

| statement | Node | before | after |
|---|---|---|---|
| `class A{m(){delete super.x}} new A().m()` | ReferenceError | ran, `true` | ReferenceError |
| `... return delete super.x ...` | ReferenceError | `true` | ReferenceError |
| a static method's `delete super.x` | ReferenceError | ran | ReferenceError |
| an object literal method's `delete super.x` | ReferenceError | ran | ReferenceError |
| `class B extends null { m(){ delete super.x } }` | ReferenceError | TypeError | ReferenceError |
| `delete super[k]`, `k.toString` throwing | ReferenceError | Test262Error | ReferenceError |
| `delete super[null.boom]` | ReferenceError | TypeError | ReferenceError |
| `delete o.a` / `delete o.missing` | `true` | same | same |
| `delete o` (a binding) | `false` | same | same |
| non-configurable property, strict | TypeError | same | same |
| `delete o?.a` | `true` | same | same |
| `super.f()`, `super.x` read, `super.x = 5` | work | same | same |

test262, the whole suite in this sandbox:

```
test262 at 2e58f87d8350: 15686 tests run, 14 skipped (modules)
  litebird   15442 pass (98.4%)  [fail 244]
```

15,438 → **15,442**, 4 gained, 0 lost — exactly
`language/expressions/delete/super-property.js`, `-method.js`,
`-null-base.js` and `-topropertykey.js`.

`make js-conformance`: 1153/1158 → **1154/1158** (99.7%), everyday probe
90/90. The one is a Node-verified corpus case for the same rule, so the change
is confirmed outside test262.

## Verification

- `tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`,
  19 assertions. With `src/js/JsEval.cpp` reverted it fails on the first one,
  so it holds the fix.
- Every expected value is Node v22.22.3's, by running the same function there.
- A wider probe of 13 cases — the three working `super` forms, plain deletes,
  a binding, a non-configurable property in strict code, an optional chain,
  a static method, an object literal method, a computed key, a nested
  expression — run through `build/litebird --run-js` and `node`: identical.
- `make -j2 test`: all **784** engine suites passed, cross-origin suite 114
  checks, 0 failures.
- `make dom-conformance`: 678/678 (100.0%), everyday probe 68/68.
- `python3 tools/conformance/run_test262.py`: the run above.
- `make verify-bytecode`: 798/798 agree, **48/48 still refused, 0 no longer
  refused, 0 failure(s)**, and `--self-test` ok (14 readings and refusal
  classification).
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py`,
  `check_rows.py`: clean.

## Also here: the eight witnesses #747 left failing

`main` at `dc7f331` — the merge of Phase 747 — failed `make verify-bytecode`
with "48/56 still refused, 8 no longer refused". Eight witnesses in
`tools/conformance/verify_bytecode_agreement.py`'s `REFUSES` list name a name
twice (`catch([a]){const a=3;a}` and seven relatives), so the **parser** now
refuses them before the compiler is asked, and both paths answer the same
`Identifier 'a' has already been declared` one layer earlier. The tool counts a
witness that stopped being refused as a failure on purpose, so this was eight
failures rather than eight quiet passes — and no CI job runs that target, which
is why no run of #747 could show it.

All eight were **taken out** rather than rewritten: each is a genuine
SyntaxError in Node v22.22.3, and a `REFUSES` entry exists only for something
the language allows and the compiler has not learned yet. Rewriting them would
have changed what the corpus measures. The list is 48 of 48 refused, 798 of 798
agree, 0 failures, with a comment at the head of `REFUSES` recording why they
left. [Finding 772 (second)](../findings/772-a-refusal-witness-outlives-its-refusal.md).

## Still open

- **The bytecode VM.** The `delete` path changed is the tree-walker's, and
  `make js-conformance` compiles script through both. Nothing was found
  differing between them here, but the phase did not write a case that runs
  `delete super.x` under both: test262 runs the interpreter only. A differential
  case for it belongs with whoever next touches `BytecodeCompiler`'s unary
  operators.
- **A `super` reference that is not a member.** None exists in the grammar, so
  the `NodeKind` test is complete; if `super` ever grows a form that is not
  `SuperMember`, this branch would need it.

## Files

`src/js/JsEval.cpp` (`case JsTokenType::Delete`),
`tests/suites/772-a-delete-of-a-super-property-is-a-reference-error.cpp`,
`docs/tasks/772-a-delete-of-a-super-property-is-a-reference-error.md`,
`docs/findings/772-a-super-reference-has-no-delete.md`,
`docs/findings/772-a-refusal-witness-outlives-its-refusal.md`,
`tools/conformance/verify_bytecode_agreement.py`, `AGENTS.md`
