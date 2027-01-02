# Finding 1765 — the throw is after the call, so the parser can carry it

**Finding 1765, Phase 1765.** The rule being implemented is a
runtime one — evaluation of the assignment target, then a
throw — and its natural home is the evaluator. But everything
observable happens *before* the throw (the call runs; nothing
else does), and everything after it is unreachable, which means
a parser desugar can carry the whole semantics: `call, throw`
as a comma sequence is evaluated exactly as the runtime form
evaluates it, in every expression position, with no evaluator
change. That is worth having when the evaluator file is claimed
by other work, and it is the second parser desugar with a
documented deviation (Phase 1603's accessor fields were the
first); the technique is sound precisely because the construct
is dead on arrival — no value ever flows out of it.

The deviations are the price, stated plainly. The thrown
`ReferenceError` is built by name lookup in the enclosing scope,
so a script that shadows `ReferenceError` locally changes what
is thrown where the runtime form throws the realm intrinsic.
The for-head block evaluates iterable-then-call but skips the
iterator protocol the real head evaluation would run before
the throw. And a call nested inside a destructuring pattern —
`({x: f()} = o)` — is still a SyntaxError: the pattern
conversion rejects it in the parser, and desugaring inside
patterns would need the evaluator's pattern binding to carry
the throw, which is the runtime work deferred. None of the
seven pinned files observes any of the three; when the
evaluator file frees up, the runtime form should replace the
desugar and the deviations with it.
