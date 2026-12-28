# 1225. The table offered seven rows the engine had finished

Rows 36 to 63 of `AGENTS.md`, mended by
[phase 1225](../phases/1225-rows-done-again.md).

## What was wrong

The same defect as [finding 1187](1187-the-board-offered-finished-work.md) and
[finding 1201](1201-rows-done.md), in a third batch: a row of "Open tasks" is
written when a defect is found and struck when it is mended, and between those
two events nobody is obliged to look again. The table is the first thing an
agent reads, so a row that is finished does not merely sit there — it is work
somebody will take, verify, and find already done.

Fourteen questions were asked of the engine, one per row, and thirteen of them
answer what Node v22.22.3 answers. Seven rows are struck. One question did not
agree, and became a row of its own.

## The three things worth keeping

**A row is a claim, and a claim is a question.** Every strike here is one
`--run-js` line with a pinned answer: a hole in a destructuring that reads
`Array.prototype`, an object whose `toString` returns a Symbol, `Object.values`
walking past a key a getter deleted, `new Error()` with no own `message`, a
duplicate `let` inside `eval`, `delete super.x`. A row is done when the engine
answers that question the way the reference does, and not when its prose reads
as though it is.

**The oracle's own numbers drift.** `verify_done_rows.py` labels each case with
the row's place in the table when the measuring phase ran — and the landing
session moves finished rows out of the table, so every later place moves up. The
array destructuring Phase 1201 measured as row 72 is row 36 today. A number in
an oracle is a record of where to look it up in the past, and a docstring now
says so, because the alternative is a checker that quietly points at the wrong
row and is believed.

**Neighbouring rows disagree, and that is the useful part.** The rows were
chosen together — the Date legacy field bound, the Symbol key conversion, the
error's own `message` — and asking them side by side is what turned up the one
that is not done: a `GMT` offset longer than four digits parses here and is
`NaN` in the browser. A sweep of one row would have struck its neighbours and
never seen it.

## What was measured, and how

`make verify-done-rows` → **22 case(s) for 21 row(s), 20 struck, 0 failure(s)**;
`--node` agrees on all 22; `check_docs.py` → **0 failure(s)**, `AGENTS.md`
**79,474 / 80,000 (526 left)**. No engine source changed.

## What is still open

- row 189, which needs 73 bytes off its 627-byte title;
- the `GMT` offset, measured and not mended, as its own row;
- 526 bytes of room, which four more short strikes would use.
