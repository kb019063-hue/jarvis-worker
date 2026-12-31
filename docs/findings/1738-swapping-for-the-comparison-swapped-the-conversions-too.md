# Finding 1738: swapping for the comparison swapped the conversions too

Finding 1738, from Phase 1738.

## What was wrong

`>` and `<=` were implemented as `js_less_than(right, left)`. The
swap is the comparison §13.5.2 asks for — but `js_less_than` does
more than compare: it converts both operands with `ToPrimitive`,
first argument first. Swapping the operands to reverse the
comparison therefore also reversed the conversions, an observable
order no other part of the expression had. The left operand's
`valueOf` ran second for exactly the two operators whose comparison
is reversed, and first-quarter for the other two, which is why the
defect hid behind `<` and `>=` passing every order test the suite
had.

## Where it came from

The helper's contract is "a before b", conversions included,
because that is what `<` needs. The reversed operators borrowed the
helper whole instead of borrowing only its comparison: there was no
way to ask for "compare these primitives right-to-left" without
also asking for "convert right-to-left", and the call sites had no
primitive values to hand it — the operands arrive unconverted. The
fix had to move the conversions to the call sites, left-first,
which is where §13.5.2 puts them, and let the helper finish the job
on values that convert idempotently.

## Why it survived

Relational results are identical either way — comparisons commute
with their operands' conversion order except when a conversion is
observable: a logging `valueOf`, a throwing one, or one that
mutates. The ordinary corpus (dates, strings, numbers, BigInts)
converts side-effect-free, so 15,669 graded cases and a thousand
unit suites never noticed; the two pinned cases that do are ES5-era
files in directories outside the graded set, and they read as
evaluation-order tests, which pass — the expressions do evaluate
left-to-right here. Only separating "evaluate" from "convert" in a
probe shows the swap.
