# Finding 1190 — the row asked for two cells; Chromium makes one

**Finding 1190.** The row said a CSS table gives a block-level improper child
and the raw text beside it "a cell each of one anonymous row", and that the
engine's one anonymous cell around both is the bug. Measured in the reference
engine this repository already installs — `@sparticuz/chromium` 158, version
`158.0.8127.0`, the build `tools/reference/diff_reference.py` measures with —
Chromium 158 makes **one** cell in **one** row, exactly as `main` does: the
block as wide as the table and 12px high, the text an anonymous block under it,
the table `18.0625px` by `24px`.

Two numbers decided it, and neither can be read off the plain page:

- A cell of the block's own, beside a cell of the text's, would be `6.03px`
  wide and the table `24.09px`; the table is `18.0625px` and the block fills it.
- With `border-spacing: 5px` the host is `34px` high — `5 + 12 + 12 + 5` — where
  two anonymous rows would be `39px`; and the block's cell is `18.0625px`, the
  table's `28.0625` minus the two spacings, not `6.03px`.

The row's `6.03125 px` and `12.03125 px` are its own reading of one cell's width
split by hand: they sum to `18.0625`, the width of the cell and of the text's
line. Its `16.5px` for the engine is the min-content estimate of three letters
at 0.55em a byte (`3 x 5.5`), the width an automatic table stopped at before
Phase 990's "An automatic table stopped at its columns' min-content widths" took
the columns' max-content width; that change is in the phase that found the row
and had already mended the number.

So no engine line changed in Phase 1190. What the phase leaves is the page that
asks the question in the reference corpus
(`tests/reference/corpus/table-block-and-text.html`, 13 named boxes, 0
disagreeing), its ledger entry, and a suite whose `border-spacing` cases fail
for one cell per child — `t5` at `28.0615 x 34` with a block `18.0615` wide.

The engine's `Range.getClientRects()` answering an empty list where Chromium
answers the text's rects is a different defect, seen while measuring this one,
and wants a row of its own.
