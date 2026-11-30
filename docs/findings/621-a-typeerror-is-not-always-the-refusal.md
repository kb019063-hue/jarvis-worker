# Finding 621 — a TypeError is not always the refusal

Phase 621. Status: **fixed.**

## 1. The audit that misread its own oracle

Phase 599's audit asked Node for `new f()` on every global function the two
engines share and listed the ones that threw: the seven ECMA globals, the
timer globals, and `structuredClone`. Re-measured, the list was half right.
`new setTimeout()` in Node **does** throw a TypeError — from the body's
argument validation ("The "callback" argument must be of type function"),
not from the construct refusal; the function carries an own `prototype`,
which is what a constructor has, and jsdom constructs its timers too. The
engine had agreed with both oracles about the timers and `structuredClone`
from the start; marking them would have been the defect. The seven ECMA
globals are the other kind: no own `prototype`, and Node's message says
"is not a constructor" in so many words.

**The discriminator that does not misread is the own `prototype` property or
the message's wording, never the bare fact of a TypeError.** A body that
validates its arguments throws for every caller, `new` or not; the construct
refusal is the one TypeError a function answers only when `new` reaches it.
This phase's first probe made the same mistake — `Reflect.construct(queueMicrotask, [])`
looked like a refusal because the body throws on an empty callback — which
is why the suite's controls assert constructibility and the finding records
the method.

## 2. What the controls asked next

With the refusal in place, the suite's timer control asked what
`Reflect.construct(clearTimeout, [])` should answer, and the engine answered
`undefined` — the body's primitive, handed out as the construction's result.
§10.2.3.4 step 12 says otherwise: a `[[Construct]]` call's result is returned
only when it is an Object, and the ordinary base is the answer otherwise.
Script functions already did this; the built-in path did not. The fix makes
the base (taking the function's `prototype` when it carries one), passes it
as the receiver, and returns an object result or the base — so `new
clearTimeout()` is `{}` here as in Node, and a built-in constructor that
returns its own object is untouched. The engine's natives still carry no own
`prototype` where Node's JS-implemented globals do; that is a shape
divergence the probe surfaces and the row leaves alone.

## 3. The lesson

An audit that measures one engine against another by *exception shape*
inherits every difference in what the bodies validate. The question "does
`new f()` throw?" has three answers — the refusal, the body's argument
error, and no throw at all — and only the second is what it looks like. Ask
what the error says, or ask whether the function has an own `prototype`,
before writing the row.
