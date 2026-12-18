# 1201. Sixteen rows said open; the engine said done for all sixteen

Rows 72 to 189 of `AGENTS.md`, mended by
[phase 1201](../phases/1201-rows-done.md).

## What was wrong

Same defect as [finding 1187](1187-the-board-offered-finished-work.md), a second
batch of it: rows of "Open tasks" whose defects were mended by later phases and
whose rows were never struck, so the table — the first thing an agent reads —
offers work that is finished. Phase 1187 struck two and named the reason it
could not strike more (121 bytes of room in `AGENTS.md`). The room is there
now, and sixteen rows were asked their own question.

All sixteen answer what Node v22.22.3 answers: a hole in a destructuring reads
the prototype, `Date.prototype.toJSON` is generic, a `Date`'s three arguments
convert in the constructor's order, an invalid `Date`'s setter converts its
argument before it reads the `NaN`, `Date.prototype[Symbol.toPrimitive]` exists,
`-000000`'s year is refused, a display year of -1 is `-0001`, `setYear` exists,
`+24:00` is not an offset, a fifth fractional digit makes the time invalid,
a subclass's default constructor fills its own array without iterating, a
refused `initMessageEvent` argument leaves every field of the event untouched,
and a `MessageEvent`'s `ports` is frozen.

## The three things worth keeping

**The oracle is a file now.** `tools/conformance/verify_done_rows.py` (and
`make verify-done-rows`) pins each question with the answer Node gave it and
exits 1 if the engine stops agreeing. A row struck on this evidence cannot
quietly become true again, and the day one of these answers changes, CI-shaped
work says so instead of a reader noticing prose. `--node` asks Node the same
questions, which is how the answers were taken.

**A question has to be the one the row was about.** Six of the first sixteen
could be answered by an engine that had not been mended — a dense array reads
the same as a hole, `toISOString` never shows a display year, a plain subclass
never iterates. A reviewer reading the pull request found all six, and each now
asks the case the phase changed. A strike is worth only the case it pins.

**A long title, or a full table, cannot be struck.** A row whose text is in a
file may weigh 700 bytes and a strike adds 112 (`~~`, `**Done in Phase 1201**`
and the three links). Row 189's title is 627 bytes on its own, so its struck row
would be 739 and `check_docs.py` refuses the file: the rule that a row is its
title and the link meets the rule that a row may weigh 700, and a title written
in a bad week is then stuck open for good. Row 189 is the one of the sixteen in
that state. The other two left standing — 72 and 102 — are the same rule at the
file's scale: merged onto `main` the thirteen strikes weigh 79,773 of 80,000,
and a fourteenth would leave 115 bytes for every lot still to land before this
one.

## What was measured, and how

`make verify-done-rows` → **17 case(s) for 16 row(s), 13 struck in Phase 1201,
0 failure(s)**; `--node` agrees on all seventeen; `check_docs.py` → **0
failure(s)**, `AGENTS.md` **79,327 / 80,000 (673 left)** on the branch and
**79,773 / 80,000 (227 left)** merged onto `main` `03dbc40`. No engine source
changed.

## What is still open

- **a lead, not a strike**: `new MouseEvent('c', { clientX: 5 }).initMouseEvent('c', true, true)`
  does not throw in litebird and leaves `clientX` at 5, where Chromium refuses the
  call with `TypeError` — the legacy initialiser has fifteen required arguments.
  Row 187 is about an argument the event *refuses*, not one it is missing, so this
  is a row of its own when the table has room for one;
- row 189, which needs 73 bytes off its title;
- rows 72 and 102, verified and waiting for 112 bytes each;
- the 313 rows still open, six of which this phase's filter found and left
  because they want a page rather than a question.
