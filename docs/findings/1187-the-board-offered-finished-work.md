# 1187. The board offered work that a phase had already finished

Row `docs/tasks/1103-array-fromasync-reads-its-source-lazily.md`, mended as far
as an agent can mend it by
[phase 1187](../phases/1187-the-rows-that-were-already-done.md).

## What was wrong

A row of "Open tasks" is written when a defect is found, and struck when it is
fixed. Nothing checks the second on the day the first is overtaken: a later
phase fixes the defect, writes the phase and the finding, edits the task file
— and leaves the row standing. The table is what an agent reads first, and the
table is then wrong.

Four of the four rows sampled in this phase's area were wrong in exactly that
way (the table is in the phase file):

- `Array.fromAsync` "reads its source lazily, 4 test262 tests fail" — it is
  lazy, and the four pass (163/163 across the nine directories this phase
  ran);
- `Reflect.ownKeys` "leaves out `Symbol.species`" — it lists it, since Phase
  1131, which the task file itself says;
- a `MessageEvent`'s `ports` "is not frozen" — it is frozen;
- an `init…Event` that throws "has already changed the event" — it has not,
  since Phases 1061 and 1074.

Five more rows next to them (`Iterator.chunks`, `@@dispose`, take/drop's
range, a sealed array's shrink, `JSON.stringify(arguments)`) are done too, and
their rows were struck long ago, so the debt there is only in the files.

## The part that is a check, not a habit

**A strike has a price and `AGENTS.md` is nearly out of it.** At `e310ba6` the
file weighs 79,567 bytes against the 80,000 it may weigh — 433 bytes. A strike
leaves the title struck through and adds the link to the phase and the finding:
**156 bytes**. Two fit; three do not. `python3 tools/ci/check_docs.py` fails a
pull request that grows the file past 80,000, so the board cannot be corrected
faster than the file is trimmed, and trimming a row's text is the landing
session's (`check_docs.py`'s `lost()` fails a pull request that takes a line
out).

That is why this pull request strikes **two** rows and names the other two.

## What was measured, and how

`python3 tools/conformance/run_test262.py` over the nine test262 directories
the rows name: **163 tests run, 163 pass**. Ten `--run-js` probes whose answers
are Node v22.22.3's, listed in the phase file. `check_docs.py`: **79,879 /
80,000 bytes (121 left), 0 failure(s)**. No engine source changed.

## What is still open

- rows 187 and 189, which want 156 bytes each and have 121;
- the other 134 open rows with a file, of which this phase says nothing: each
  is verified by asking the engine, and the question is the row's own.
