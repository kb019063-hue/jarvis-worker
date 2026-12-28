# Phase 706 — a bare `delete` asks the same table as the property form

Task: row 36 of "Open tasks", "The global object's `[[Delete]]` agrees with its
own `[[GetOwnProperty]]`, since Phase 431" (text in
[`docs/tasks/the-global-objects-delete-agrees-with-its-own.md`](../tasks/the-global-objects-delete-agrees-with-its-own.md)).
Finding 706. Not claimed by any open pull request when this phase began.

Phase 431 fixed the *property* spelling of a global delete and left the
*identifier* spelling asking a different question, so one property of one
object had two answers chosen by how it was spelled:

```
delete globalThis.JSON   // true,  typeof JSON === "undefined"   (Phase 431)
delete JSON              // false, typeof JSON === "object"       (before this phase)
```

Node v22.22.3 answers `true` to both and makes the bare name a ReferenceError
afterwards.

## What was wrong

`JsInterpreter::eval_unary`, the `Delete` case, has a branch for a Member or
Index operand (the property spelling) and one for an Identifier operand (the
bare spelling). The first calls `JsValue::delete_property`, which reaches the
global object's `own_property_hook` and asks `is_configurable_binding` — the
single table Phase 431 built. The second looked the name up in the environment
chain and asked `Binding::is_deletable`, a flag whose only meaning is
§19.2.1.1.1's sloppy-`eval` `var`, then answered `false` for everything else.

That is right for a declarative binding, which is not a property and cannot be
deleted. It is wrong for every name the global environment holds as an own
property of the global object, where the question is §9.1.1.4's
`[[Configurable]]`: a library global (`JSON`, `Math`, `parseInt`, `RangeError`,
`Array`, `Object`) and a sloppy implicit global (`x = 1`) are both
`{configurable: true}` and both answered `false`.

## What changed

- `src/js/JsEval.cpp`, `eval_unary`'s `Delete` identifier branch: the owner of
  the binding is found first, and when it is the global environment the answer
  comes from `is_configurable_binding`, with a `true` calling `remove_own` so
  the binding goes. The property goes with it through
  `m_global_object.delete_property(name)`, because a binding removed alone
  would leave the name reachable through the object — the trade Phase 431
  refused, and for the same reason.
- The same clause is added to the `with`-ancestor loop that runs when a `with`
  is in scope, since a `with` body can reach the global record by an
  identifier identically.
- `include/litebird/js/JsInterpreter.hpp`, `is_configurable_binding`: a lexical
  binding answers `false` (`if (binding.is_lexical) return false;`). It lives in
  the global environment's declarative half and is not a property of the global
  object, so it can never be configurable. The suite caught this: the first
  version of the fix asked only `is_permanent`, and `let x = 1; delete x`
  answered `true` and removed the binding, where Node answers `false`. Putting
  it in the table rather than in each caller is the point — a table consulted
  from two places has to hold the whole answer.

What does **not** change: a top-level `var` and a function declaration stay
non-configurable (§9.1.1.4), `undefined`/`NaN`/`Infinity` stay the three
permanent values (§18.1.1-§18.1.3), a `let`/`const`/`class` is still not a
property at all, a `var` in a function scope is still not deletable, and a
sloppy `eval`'s `var` is still deletable. Each has an assertion in the suite.

## Effect, measured against Node v22.22.3

Every row was run as a script in both engines (`vm.runInThisContext` for Node,
so a bare `var` is the global object's and not a CommonJS module's):

| statement | Node | before | after |
|---|---|---|---|
| `delete JSON` | `true`, `typeof JSON` is `"undefined"` | `false`, `"object"` | `true`, `"undefined"` |
| `delete Math` | `true` | `false` | `true` |
| `delete parseInt` | `true` | `false` | `true` |
| `delete RangeError` | `true` | `false` | `true` |
| `x = 1; delete x` | `true`, bare `x` then throws | `false`, `1` | `true`, throws |
| `delete globalThis.JSON` | `true` | `true` | `true` |
| `var v = 1; delete v` | `false` | `false` | `false` |
| `let l = 1; delete l` | `false` | `false` | `false`, still `1` |
| `delete undefined` | `false` | `false` | `false` |
| in a function, `var q; delete q` | `false` | `false` | `false` |
| in a function, `eval('var m = 1;'); delete m` | `true` | `true` | `true` |
| `with (o) { delete p }` | `true`, `p` gone from `o` | `true` | `true` |

test262, run on the whole suite in this sandbox:

```
test262 at 2e58f87d8350: 15686 tests run, 14 skipped (modules)
  litebird   15419 pass (98.3%)  [fail 267]
```

`language/expressions/delete` **62 → 65 of 69**, the three gained being exactly
the three the failures predicted, and nothing lost in the full run (15,416 →
15,419 pass):

- `11.4.1-4.a-8.js` — `var d = delete JSON;` is `true`
- `S11.4.1_A3.2_T1.js` — a top-level `x = 1; delete x` is `true`
- `S11.4.1_A3.3_T1.js` — the bare `x` after that delete is a ReferenceError

The four still failing in that directory are all `super`-property deletes
(`super-property.js`, `super-property-method.js`, `super-property-null-base.js`,
`super-property-topropertykey.js`: "Expected a ReferenceError"), a separate
gap this phase does not touch.

## Verification

- `make -j2 suite SUITE=tests/suites/706-…`: 1 suite passed, 21 assertions.
  With the source change stashed the suite fails at the first `delete Math`
  assertion, so it holds the fix.
- `make -j2 test`: all **727** engine suites passed; cross-origin
  Window/Location suite 114 checks, 0 failures.
- `make js-conformance`: 1153/1158 (99.6%), everyday probe 90/90.
- `make dom-conformance`: 678/678 (100.0%), everyday probe 68/68.
- `python3 tools/conformance/run_test262.py`: the full run above, and
  `built-ins/Object` 3327/3411 unchanged.
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py`,
  `check_rows.py`: clean.

## Still open

- Four `super`-property `delete` tests, above. `delete super.x` must be a
  ReferenceError and is not; the bare-delete bug of this phase is unrelated.
- `built-ins/AggregateError` is 22 of 25 on this branch both before and after
  the fix; the three left need `Proxy` and `$262`. Row 14's "or a deletable
  global" clause was already stale — see the correction in the finding.

## Files

`src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`,
`tests/suites/706-a-bare-delete-asks-the-same-table-as-the-property-form.cpp`,
`docs/tasks/the-global-objects-delete-agrees-with-its-own.md`,
`docs/findings/706-one-delete-two-answers-chosen-by-spelling.md`,
`docs/phases/706-a-bare-delete-asks-the-same-table-as-the-property-form.md`,
`AGENTS.md`
