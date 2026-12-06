# `text-decoration` expands too far

**`text-decoration` expands too far** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

`text-decoration: none` reads back `none solid rgb(0, 0, 0)` and `text-decoration:
line-through` reads `line-through solid rgb(0, 0, 0)`; both references read `none` and
`line-through`. CSS Text Decoration 3 §2: the shorthand sets its longhands —
`text-decoration-line`, `-style`, `-color` and `-thickness` — and its computed value is serialised
from what the shorthand set, so one that named only a line does not gain a style and a colour from
the longhands' initial values. Seven answers of Phase 806's differential.

**Still open:** The shorthand's own serialisation: write the fields that were set, in the shorthand's order,
and omit the rest. The longhands agree already (`text-decoration-style` reads `solid` only when it
was set), so this is a serialiser for one shorthand and a check of the others that use the same
"write every field" rule.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, `text-decoration` and its longhands)

## Described in

CSS Text Decoration 3 §2,
`docs/findings/806-what-three-implementations-answer.md` (cause 8)

## Note

`text-decoration: underline dotted red` agrees today, so the fix must keep the answer for
a shorthand that did set every field.

## Phase 838

The computed shorthand now omits semantic initial components and includes
noninitial thickness; the seven computed-ledger disagreements are gone. See
[phase 838](../phases/838-text-decoration-computed-serialization.md) and
[finding 838](../findings/838-text-decoration-initial-values.md) for measured
cases, inheritance, and remaining limits. The claim that a longhand reads
`solid` only when set above was not right: it reads its initial `solid` even
when it was not set.
