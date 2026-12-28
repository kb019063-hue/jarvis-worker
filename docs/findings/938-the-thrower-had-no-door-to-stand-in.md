# The thrower had no door to stand in

**Finding 938.** The engine had a perfect %ThrowTypeError% and nowhere to
put it. The poison pill on `%Function.prototype%` — `caller` and `arguments`
as throwing accessors — matched Node in every probe, down to the error
message. But `make_arguments_object` ended its strict branch with a comment
instead of a property:

```cpp
// in strict code the object does not have it at all — which the `else`
// below leaves alone, so `arguments.callee` there is `undefined`
```

Thirteen test262 cases read `.get` off
`Object.getOwnPropertyDescriptor(strictFn(), "callee")` and got *Cannot read
properties of undefined* — a message naming neither the property nor the
defect. Two separate suites had even pinned the wrongness: 372 asserted
"nothing owns the name" and 744 recorded `typeof arguments.callee` as
`'undefined'`. The language is unambiguous (`10.6-13-c-1-s`: "Accessing
callee property of Arguments object throws TypeError in strict mode"), and
Node throws. The `else` was not a missing feature; it was a wrong answer
with a comment defending it.

**The second surprise: strictness was the wrong key.** The unmapped shape was
gated on `!node.is_strict`, but §10.4.4 keys it on strictness *or*
non-simple parameters. A sloppy `function h(a = 0, b)` got the sloppy data
`callee` (and Node throws there). The parser already computed
`simple_params` ("identifiers only: no defaults, rest or patterns") for the
parameter mapping; the `callee` shape just never asked it. One `&&` later,
strict functions of every kind and sloppy non-simple functions all answer
through the same accessor — while sloppy simple methods, generators and
async functions keep the data `callee` Node gives them.

**The third surprise: the thrower read back is the thrower pinned.** The
thirteen tests do not only need *a* thrower on `callee`; `frozen.js`,
`extensible.js`, `length.js`, `name.js` and `property-order.js` pin the
thrower's own integrity, and `unique-per-realm-function-proto.js` demands it
be *the same function* as `%Function.prototype%`'s. Reading the installed
`caller` getter back off the prototype gives identity for free — and forced
the three-line hardening where the thrower is made (`name`/`length` to flags
`0`, cell non-extensible). A fresh thrower per arguments object would have
passed twelve tests and failed the thirteenth; fixing only the accessor
would have passed nine.

**What was deliberately not installed: `caller`.** The spec's
CreateUnmappedArgumentsObject defines both `caller` and `callee`, but
test262's `arguments-caller.js` is titled "arguments.caller does not exist"
and V8 has no such property — descriptor `undefined`, access `undefined`,
no throw. The oracle consensus beats the spec paragraph: `callee` only.

**Measured.** Targeted test262 `built-ins/ThrowTypeError` plus
`language/arguments-object`: 239 → 256 of 277, 17 gained and 0 lost. Ten
differential probe blocks print byte-identical output under Node v22.22.3
and this build (the `main` baseline diverges on 7). Suite 938 pins all ten,
alone and under ASan; suites 372 and 744 were corrected where they stand.
What stays open is measured too: a partial redefine of a mapped place keeps
the mapping but drops the value (`false,1,` where Node says `false,1,1`),
14 cases —
`docs/tasks/938-mapped-places-lose-their-value-on-a-partial-redefine.md`.

**The rule it leaves.** *When a helper exists to be reached — a thrower, a
species getter, an adder — the defect is rarely in the helper; it is in the
door that was never built to it. And the key on that door is worth checking
against the spec's own words, because "strict code" and "unmapped arguments"
are two different sets wearing the same comment.*
