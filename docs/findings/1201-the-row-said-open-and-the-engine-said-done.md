# 1201. Sixteen rows said open; the engine said done for fifteen of them

Rows 72 to 189 of `AGENTS.md`, mended by
[phase 1201](../phases/1201-rows-that-were-done.md).

## What was wrong

Same defect as [finding 1187](1187-the-board-offered-finished-work.md), a
second batch of it: rows of "Open tasks" whose defects were mended by later
phases and whose rows were never struck, so the table — the first thing an
agent reads — offers work that is finished. Phase 1187 struck two and named the
reason it could not strike more (121 bytes of room in `AGENTS.md`). The room is
there now, and sixteen rows were asked their own question.

Fifteen answer what Node v22.22.3 answers: `Date.prototype.toJSON` is generic,
`setFullYear`'s three conversions run left to right, an invalid `Date`'s setter
converts its argument before it reads the `NaN`, `Date.prototype[Symbol.toPrimitive]`
exists, `-000000`'s year is refused, a display year of -1 is `-000001`,
`setYear` exists, `+24:00` is not an offset, a fourth fractional digit is read,
a subclass's default constructor fills its own array, a refused
`initMessageEvent` argument leaves the event untouched, and a `MessageEvent`'s
`ports` is frozen.

## The two things worth keeping

**The oracle is a file now.** `tools/conformance/verify_done_rows.py` (and
`make verify-done-rows`) pins each question with the answer Node gave it and
exits 1 if the engine stops agreeing. A row struck on this evidence cannot
quietly become true again, and the day one of these answers changes, CI-shaped
work says so instead of a reader noticing prose. `--node` asks Node the same
questions, which is how the answers were taken.

**A long title cannot be struck.** A row whose text is in a file may weigh 700
bytes, and a strike adds 132: `~~`, `**Done in Phase 1201**`, and the links to
the phase, the finding and the task file. Row 189's title is 627 bytes on its
own, so its struck row would be 759 and `check_docs.py` refuses the file. The
rule that a row is its title and the link meets the rule that a row may weigh
700, and a title written in a bad week is then stuck open for good. Phase 1201
chose the shortest file names it could (`docs/phases/1201-rows-that-were-done.md`)
to keep the note at 132 bytes for exactly this reason; a title of 568 bytes or
more is past saving. Row 189 is the one of the sixteen in that state.

## What was measured, and how

`make verify-done-rows` → **17 case(s) for 16 row(s), 15 struck in Phase 1201,
0 failure(s)**; `--node` agrees on all seventeen; `check_docs.py` → **0
failure(s)**, `AGENTS.md` **79,851 / 80,000 (149 left)**. No engine source
changed.

## What is still open

- row 189, which needs 60 bytes off its title;
- the 313 rows still open, six of which this phase's filter found and left
  because they want a page rather than a question;
- 149 bytes of room in `AGENTS.md`, which is one more short row's strike.
