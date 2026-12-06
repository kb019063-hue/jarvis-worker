# A kind is not a value

A refusal that says "A symbol could not be cloned." is not wrong about the
cloning; it is wrong about *which value* was refused. That distinction is
invisible when the test asks only whether an error was raised — and it was
invisible here for two phases, because the check Phase 691 wrote looked at the
beginning and the end of the sentence (`DataCloneError: ` … ` could not be
cloned.`) and never at the middle.

Two things made it survive:

**One branch for everything that was not a function.** Phase 695 gave a
function its source text, because a function's source text is the obvious
thing to quote. Every other value fell through to `"A " + kind`, and a kind is
a constant — there is no way to make `"A " + kind` say `Symbol(s)`. A branch
added for one case left the other cases in a shape that could not be extended,
so the later fix had to go into the same place rather than beside it.

**Two refusal paths, one defect.** `postMessage` and `structuredClone` each
refuse in their own code, and both had the same fault in different words —
`A WeakMap` in one, `a host or exotic object` in the other. A fix applied to
one would have left a page that used the other still saying the wrong thing,
and only a test that asks all three entry points would have caught it. The
three-shape figure is what makes the suite worth more than the fix.

The general lesson is the one Phase 691 already wrote down and this phase is
the second half of: a refusal has two parts, the class it raises and the
sentence it raises with, and a test that checks only the first will pass on a
sentence that names nothing.
