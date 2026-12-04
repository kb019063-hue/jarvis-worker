# Finding 794 — four rows kept their open titles after the phases that closed them

**Severity:** documentation. The engine was right: each closing phase's suite
passes. The table still listed the four items as open, so a survey of the table
picked them up as work to do.

**Found by:** the follow-up to Phase 785, which asked whether the other "since
Phase N" rows were done. Each of these four has a closing phase, and that phase's
suite passes.

## Where it came from

At `b6db65f`, the phases that closed the four items had landed their docs:

- Phase 503 (inline-block baseline padding) closed the inline-block row, which
  was written for Phase 274.
- Phase 680 (array length shrink) closed the sparse-index clause of the array row,
  which was written for Phase 428.
- Phase 475 (`roundRect` negative dimensions) closed the negative-dimension clause
  of the `roundRect` row, which was written for Phase 466.
- Phase 706 (a bare `delete`) closed the identifier clause of the global-object
  row, which was written for Phase 431, with Phase 690 closing the implicit-global
  clause.

In every case the row was still unstruck and still titled "since Phase N" when the
closing phase landed. Each closing phase named the row's phase in its own
write-up, but none struck the row or named its own closure in the table.

## Why it survived

- **The closing phase looked complete.** Its own suite passed, and its write-up
  named the phase it closed, so the closure felt recorded.
- **The row title is a statement of history.** "Since Phase 274" reads as done,
  and a row only looks open when a reader checks its open clauses.
- **Nothing compares the table with the closing phases.** A stale row only costs
  something when someone picks it.

## Lesson

A phase that closes a clause of another phase's row should strike that row, or
name its closure in the row, in the same change. Otherwise the row keeps its
open-looking title for good.
