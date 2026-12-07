# A property settled early is a property the loop skips

Phase 817 fixed `revert` in the cascade loop and passed every test it had. The
tests were the problem, and so was the shape of the code it was fixing.

**The loop skips three properties.** `font-size`, `color` and `color-scheme` are
applied before the source-order loop, because `em` and `ex` elsewhere on the
element resolve against its own size and the size has to be known first. The
loop then `continue`s past them. Any reset written inside that loop — `all`,
the `font` shorthand — silently does not reach them. Phase 817 knew this and
wrote `reapply_after` for it, and `reapply_after` only re-applies declarations
written *after* the reset. Under `all: revert` with nothing after it, the three
properties were never touched at all. The fix was correct for the case it was
written against (`#q { all: initial; color: green }`, where something *is*
after) and wrong for the case it was named after (`all: revert`, where nothing
is).

**A suite of one element tests one element.** Phase 817's suite asserted
`all: revert` on a single `<div>` and checked `display` and `margin-top`. A
`div` has no font, weight, margin or colour in the user-agent sheet, so it is
the one element on which this defect cannot be seen. The task file said what
the suite wanted — "a suite of its own with one element of each kind above" —
and the suite that was written had one element. A suite that follows the fix
rather than the defect will always agree with the fix.

**The same sentence, written twice, in two cascades.** This engine resolves
style twice: once into typed values for layout and paint, once into text for
`getComputedStyle`. Phase 817 taught `revert` to mean "the user-agent layer" and
then, in the read-back resolver, answered it with `display` alone and the
initial value for everything else — the same mistake as the layout resolver,
made separately, because the two files do not share the answer. Each had its
own sub-paths that re-read the block (`font_size_px`, `font_weight_of`), and
each of those read a `revert` as a literal value. Three places to fix for one
rule, and a fix in one of them passes whichever test was written for it.
