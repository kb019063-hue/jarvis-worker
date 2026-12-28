# Phase 1190 — a table's block-level child and its text are one cell, and the row asked for two

Task: "A table wraps a block-level child and its raw text in one anonymous cell"
(`docs/tasks/990-a-table-wraps-a-block-child-and-text-in-one-cell.md`).
Finding 1190; agent Egret.

## 1. What the row said

`<div style="display:table"><i style="display:block">x</i>one</div>` with
`font: 10px/12px monospace` is `16.5px` wide here and `18.0625px` in Chromium
158.0.8127.0, "`6.03125px` and `12.03125px` side by side: Chromium gives the
block and the text a cell each of one anonymous row, and the engine wraps both
in one anonymous cell". The reading was that `normalize_table_children`
(`src/layout/LayoutTree.cpp`) should stop reusing one generated cell for a run
of improper children.

## 2. What Chromium does

This sandbox can measure it. `build/reference` carries the reference engine
`tools/reference/diff_reference.py` installs — `@sparticuz/chromium` 158, the
same build CI measures with — and a page laid out in it answers the question
the row asks:

    t1  block `x` then text `one`   18.0625 x 24   block (0,0) 18.0625 x 12
    t2  text `one` then block `x`   18.0625 x 24   block (0,12) 18.0625 x 12
    t3  two blocks                  6.0313 x 24    (0,0) and (0,12)
    t4  text alone                  18.0625 x 12
    t5  t1 with border-spacing 5px  28.0625 x 34   block (5,5) 18.0625 x 12
    t6  t3 with border-spacing 5px  16.0313 x 34

**One cell, one row.** The block is as wide as the table and the text is an
anonymous block under it, which is `24px` high and not `12px`: two cells side by
side would be `12px` high, `24.09px` wide, and the block `6.03px` wide.

`border-spacing` is the only thing outside the table that can see which of the
two trees it is, and it says one row: `5 + 12 + 12 + 5` is `34`, where two
anonymous rows would be `5 + 12 + 5 + 12 + 5` = `39`. The block's cell is
`18.0625px` — the table's `28.0625` minus the two spacings — where a cell of its
own beside the text's would be `6.03125px`.

So the row's two numbers are one cell's width split by hand: `6.03125 +
12.03125 = 18.0625`, and `18.0625` is exactly what the widened cell is. The
`16.5px` is the other half of the story and no cell's: it is the min-content
estimate of three letters at 0.55em a byte (`3 x 5.5`), the width an automatic
table stopped at until Phase 990's own "An automatic table stopped at its
columns' min-content widths" took the columns' max-content width instead. That
change is in the phase that found the row, and it mended the number before the
row was measured again; the tree the row pointed at was never wrong.

## 3. What changed

No line of the engine. The phase is a measurement and a pin:

- `tests/reference/corpus/table-block-and-text.html`, a new page for the
  reference-engine diff: 13 named boxes, the six hosts above, one concern.
  `tests/reference/ledger.json` gains its entry, written by
  `python3 tools/reference/diff_reference.py --write` and not by hand.
- `tests/suites/1190-a-table-wraps-a-block-child-and-text-in-one-cell.cpp`, 15
  assertions over the same six hosts plus the same content in a
  `display: table-row` host, so the tree cannot go back to one cell per child
  without a suite failing. The `border-spacing` cases are the ones that can see
  it: `t5` is `28.0615 x 34` and its block `18.0615` wide, where one cell per
  child is `39` high and `6.0205` wide.

  The assertions write no letter's width down. A letter's advance is the face's
  and not the layout's, and CI's build measures it `6.00097px` where this
  sandbox's measures `6.02051px`: a first version of the suite wrote `18.0615`
  and CI answered `a1: got 18.0029, want 18.0615`. The suite now measures a
  one-letter table first (`#t0`) and asks for `3 x` and `1 x` that, which is the
  same sentence about the structure and none about the font.

An attempt in this phase to give each block-level improper child a cell of its
own was written, measured and dropped: with it the table became `24.082px` wide
and its block `6.0205px` wide, where Chromium has `18.0625` for both. The other
candidate was a row of its own for the block; on the plain page it is
indistinguishable from one cell (the block fills the one column either way), and
on the `border-spacing` page it is not — it would put `5px` between two rows,
`39px` where Chromium has `34px`. It was not written, for that reason and
because §17.2.1's rule 4 puts every consecutive improper sibling in one
anonymous cell.

## 4. Verified

- `python3 tools/reference/diff_reference.py --binary build/litebird` →
  `36 pages measured, 321 boxes graded: 36 pages agree with Chromium, 0 boxes
  disagree`, the new page `table-block-and-text: 13 boxes` among them.
- `make test` → `All 1075 engine test suites passed successfully!` and
  `114 checks, 0 failure(s)` for the cross-origin suite.
- The engine's own numbers in this sandbox: `t1 18.0615 x 24`, `a1 (0,0)
  18.0615 x 12`, `t5 28.0615 x 34`, `a5 (5,5) 18.0615 x 12`. The only
  difference from Chromium's is the letter's own measure — `6.02051px` against
  `6.03125px` — which is the font's and not the layout's, and CI's own face
  (`6.00097px`) is the same page with the same tree.

## 5. Still open

Nothing of the row's. The engine's `Range.getClientRects()` answers an empty
list where Chromium answers the text's rects (a probe of this phase read
`none` for three of them), which is not this row and wants a row of its own; no
row can be added while `AGENTS.md` is 79,567 of 80,000 bytes.

The row is struck through in `AGENTS.md`, saying it was mended before Phase
1190, and its file is this task's record.
