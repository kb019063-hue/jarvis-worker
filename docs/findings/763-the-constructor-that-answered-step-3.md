# The constructor that answered step 3 to a step 1 question

**Finding 763.** `Object` had one branch. The standard has three, and the
first is a `return` that never reads the argument.

```
§20.1.1.1
1. If NewTarget is neither undefined nor the active function, then
   a. Return ? OrdinaryCreateFromConstructor(NewTarget, "%ObjectPrototype%").
```

**What it did instead.** `return js_to_object(value)` — step 3 — for every
call that was not `null`/`undefined`. So the argument's own properties were
copied onto whatever object was being made:

```
class O extends Object {}
new O({a: 1})                          // .a is 1; Node says undefined
Reflect.construct(Object, [{b: 2}], O) // .b is 2; Node says undefined
```

**Why it is worse than a wrong value.** A subclass of `Object` is a wrapper:
its state is what its own constructor sets. Every own property of whatever a
page passed to `super(...)` appeared on the instance as if the subclass had
set it, and `Object.getOwnPropertyNames` listed them. A serialization,
a `structuredClone`, a `for...in`, or any `Object.keys` over such an object
saw fields nobody wrote. `Object` is the parent of nearly every wrapper class
in the language's own library, so the shape of the bug is "one constructor
that is also everybody's superclass".

**Why one guard is not enough.** `current_new_target()` is non-null exactly
when `new` named a function other than the native that is running — the
subclass and `Reflect.construct` cases. It is *null* for `Object(x)` **and**
for `new Object(x)`, and those two differ: the first makes nothing and returns
`x` itself (`Object("a")` is a String object, not a copy of one); the second
makes an object and copies `x`'s own properties. `current_is_construct()`
separates them. **Two questions, two predicates**: "is something else being
made" and "is anything being made".

**Measured.** test262 `built-ins/Object` **3333 → 3334** of 3411, and the whole
suite **37,829 → 37,830** with nothing fewer; the case is
`subclass-object-arg.js`. The repository's own js-conformance corpus does
**not** move: it reads 1154/1158 on both binaries, this branch and `main`'s
tree, built side by side and compared case for case. An earlier draft of this
finding claimed it did; the corpus was run with `--json` on both and every
result is identical, so the claim is withdrawn rather than left standing.
`built-ins/Object`'s other 76 failures are unchanged and each needs `Proxy`
(58), `BigInt` (12), resizable `ArrayBuffer` (2), or a global the engine has
not got (5).

**The rule it leaves.** *A step that is a `return` is not a branch you can
fall past.* The engine's constructor was written as a two-case expression
because, for everything a page normally writes, step 2 and step 3 are the
whole story. Step 1 has no case in ordinary code — it exists so that a
subclass can be a subclass — and that is exactly the kind of step a
hand-written constructor drops.

**Not this finding.** `Object.create`, `Object.assign` and the spread of an
object are *supposed* to read the argument's properties, and were checked
against Node in the same session and were right. The failure is only in the
constructor's step 1.
