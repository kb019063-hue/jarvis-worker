# An unclosed `calc(` is dropped here, and both references keep it

`style.setProperty('width', 'calc(1px')` — an unclosed function. jsdom 31.0.0 and
Chromium 158.0.0 both keep it as `calc(1px)`; this engine answers `''`.

Measured by Phase 973 at **200 graded answers**: `make diff-values`,
`tests/computed/values-ledger.txt`, question `unclosed-value`.

**The specification is on this engine's side.** An unclosed function is not a valid
`<calc()>` — CSS Values 4 §10.1 requires the closing parenthesis, and a declaration
whose value cannot be parsed should be dropped by `setProperty`, which is what this
engine does. Two independent implementations are more forgiving, and the lanes grade
what the shipping references produce, so the disagreement is recorded rather than
argued away.

**Why it is a row at all.** Because the ledger is a debt that may only fall, and a
line may not be removed by deciding the engine was right. If the engine's behaviour
is the one to keep, the row closes when the *references* change or when the corpus
stops asking the question with a written note in this file saying why — not by
editing an expectation.

**What a fix would look like**, if one is wanted: accept an unterminated function at
the end of a value and serialize it back as written, which is what both references
do, and is a deliberate departure from the grammar. The alternative — and the
cheaper one — is to leave the engine strict and let this row stand as the one place
the differential prefers the references' leniency to the standard.
