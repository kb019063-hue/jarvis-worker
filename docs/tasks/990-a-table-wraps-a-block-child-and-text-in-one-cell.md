# A table wraps a block-level child and its raw text in one anonymous cell

`<div style="display:table"><i style="display:block">x</i>one</div>` with
`font: 10px/12px monospace` was `16.5px` wide in the engine and `18.0625px` in
Chromium 158.0.8127.0 — `6.03125px` and `12.03125px` side by side: Chromium
was said to give the block and the text a cell each of one anonymous row, while
the engine wrapped both in one anonymous cell whose text's line (`18.0615px`)
was wider than it. Measured on 9 December 2026 on the merge base `a7a3bcee`.

## Measured in Phase 1190: the row asks for a tree Chromium does not make

Chromium 158.0.8127.0, in this sandbox's `build/reference`, lays that page out
as **one** anonymous cell in **one** anonymous row, the block 12px high and the
text an anonymous block under it, and the table 24px high — not two cells side
by side. The two numbers the row split by hand are the one cell's width:
`6.03125 + 12.03125` is `18.0625`, the width of the text's line, and a cell of
the block's own beside a cell of the text's would make the table `24.09px` wide
with the block `6.03125px`, which is not what any of the numbers says.

`border-spacing` is what a table's outside can see of the difference, and it
says one row: with `border-spacing: 5px` the same host is `28.0625px` by
`34px` (`5 + 12 + 12 + 5`) where two anonymous rows would be `39px`
(`5 + 12 + 5 + 12 + 5`), and the block is `18.0625px` wide — the table's width
minus the two spacings — where a cell of its own would be `6.03125px`.

The engine already agrees with every one of those numbers, on this host and on
the same content in a `display: table-row` host: the page is
`tests/reference/corpus/table-block-and-text.html`, 13 named boxes, and
`python3 tools/reference/diff_reference.py --binary build/litebird` prints
`36 pages measured, 321 boxes graded: 36 pages agree with Chromium, 0 boxes
disagree`. The `16.5px` is the min-content estimate of three letters at 0.55em
a byte (`3 x 5.5`), which is the width an automatic table stopped at; Phase
990's own "An automatic table stopped at its columns' min-content widths"
replaced it with the columns' max-content width before this row was measured
again, and the row's root was never the cell's shape.

**Nothing of the task's is still open.** No line of the engine changed in Phase
1190: the phase measured the page against the reference and pinned it — the
corpus page above, its entry in `tests/reference/ledger.json`, and
`tests/suites/1190-a-table-wraps-a-block-child-and-text-in-one-cell.cpp`, whose
`border-spacing` cases fail for a tree of one cell per child.

## Files

`tests/reference/corpus/table-block-and-text.html`,
`tests/reference/ledger.json`, `tests/suites/`

## Described in

CSS 2.1 §17.2.1 (anonymous table objects);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4;
`docs/phases/1190-a-table-makes-one-cell-of-a-block-child-and-its-text.md`

## Note

Found through the table parent of a block-level generated box. Start from the
anonymous row `normalize_table_children` makes for a child that is not a proper
table child, and from what it does with the raw text beside it.
