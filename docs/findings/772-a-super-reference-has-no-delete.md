# Finding 772 — a super reference has no `[[Delete]]`

`delete super.x` is a ReferenceError, and the engine answered `true`:

```
$ echo 'class A { m(){ delete super.x; } } new A().m()' > d.js
$ node d.js
ReferenceError: Unsupported reference to 'super'
$ build/litebird --run-js 'class A { m(){ delete super.x; } } new A().m()'
                                   # (nothing: it ran, and answered true)
```

It was four failing test262 cases out of 248, and they were four different
messages — `Expected a ReferenceError to be thrown but no exception was thrown`,
`Expected a ReferenceError but got a TypeError`, `... but got a Test262Error`,
twice each across the variants. Read one at a time they look like three
separate holes. Read as the directory `language/expressions/delete/` they are
one rule, §13.5.1.1 step 2.

## Why it was easy to miss

The engine is not short of `super` support. `eval_super_member` reads one,
`eval_super_member_callee` calls one, and assignment writes one through
`get_with_receiver` so that the *receiver* is `this` and not the base. `delete`
is the one operator that never asks for a value and so never went near any of
them: it evaluated the object and called `delete_property`, and a super
property is a different node kind that happened to have an `object`-shaped hole
where the ordinary path looked for a base.

The tell, once the four were read together, was the `Test262Error`:
`super-property-topropertykey.js` makes the computed key an object whose
`toString` throws, and the engine's answer was that error — proof the key had
been converted, which step 2 forbids before it throws.

## The two things step 2 does at once

It is worth keeping both, because a fix that did only one would pass two of the
four tests:

- **the exception kind.** A super property has no `[[Delete]]`, so this is a
  ReferenceError and not the TypeError that a `[[Delete]]` returning false
  becomes in strict code — and it is not sloppy code's `false` answer either.
- **the place in the order.** Step 2 is before the reference is evaluated for
  what it does. So `delete super[k]` does not convert `k`, and
  `class B extends null { m(){ delete super.x } }` throws ReferenceError
  instead of the TypeError the null base would give. The engine threw three
  different wrong things across the four cases precisely because it reached
  the ordinary path at three different depths.

## Why the fix is one line and not a reference model

The engine has no reference values: `delete` decides from the parsed node, not
from an evaluated reference. That looks like it should be insufficient, and for
a general `IsSuperReference` it would be. But the grammar writes a super
reference exactly two ways, `super.IdentifierName` and `super[Expression]`, and
both parse to `NodeKind::SuperMember`. So a test on the operand's kind is the
whole of step 2 here.

That is worth recording because the next operator to need `IsSuperReference`
will find the same shortcut — and because it will stop being available the day
`delete` handles a reference that has been passed through something, which is
what a `Proxy` or a spread of references would be.
