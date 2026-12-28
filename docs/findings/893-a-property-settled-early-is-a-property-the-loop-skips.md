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

**A table beside the thing it describes is a second answer.** The read-back
resolver cascades the element defaults themselves (`kElementDefaults`), and
beside that cascade it kept `user_agent_value`, a hand-written table of what
the sheet "says": 28px for an `h1`, `#0066cc` for a link, `0px` for a `td`'s
padding. The cascade and the table disagreed from the day the table was
written — `2em` against 16px is 32px, `rgb(0, 0, 238)` against `#0066cc`, and
`td, th { padding: 1px }` which the table did not mention at all — and because
`revert` was answered from the table, an element with `all: revert` read back
as numbers the same page never painted. The landing session found it by asking
the plain element beside it. The table is now the fallback only for what no
rule spells out, and `revert` asks the cascade.

**An empty answer is not the initial value.** CSS Cascade 5 §7.3.1: where the
earlier origin says nothing, `revert` is `unset`; `unset` on an inherited
property is the parent's value. The read-back resolver answered the initial
value whenever the sheet was silent, which is the same mistake `main` had made
in the layout resolver, and it read a reverting span as black and 400 under a
parent that set its colour and weight — worse than `main`, which at least
inherited. `font_size_px` had it too and stopped its walk at 16px, so a
reverting span under a 72px `line-height` read 48px.
