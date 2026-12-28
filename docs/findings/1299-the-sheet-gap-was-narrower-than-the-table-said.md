# Finding 1299 — the sheet's gap was narrower than the table said

Task 873's table (measured 7 December, `main` at `966c74d`) counted 24 of the
40 elements asked differing between what layout drew and what the standard's
sheet answers, and named `td, th` among them. Between that day and this row's
step 2, the landed phases had quietly closed more than half of it: `p`'s em
margins (Phase 1070), the lists' indent and margins (Phase 1130), the
blockquote's (Phase 1146), the italic and monospace element families, `body`'s
8px — and the table cells' 1px padding, which the cellpadding hint
(`include/litebird/dom/TableCellPadding.hpp`) has carried into layout all
along, so the table's `td, th` row was wrong when it was written: layout
already had the 1px the standard's sheet answers.

Phase 1299 measured the row's own recipe per element before changing
anything, found what actually remained — the six headings' sizes, margins and
missing bold, the `figure`/`dl`/`dd`/`menu`/`dir` margins, the relative sizes
`smaller`/`larger`, and the fieldset's and legend's padding — and carried
exactly those into the sheet, written as the standard writes them (em, and
the relative keywords) so the composition comes with the numbers.

Two consequences worth keeping: the corpora did not move at all (reference
pages pin their styles, so neither `reference-diff` nor the reftest ledger
saw the old sheet's numbers — the expected "every page with a heading moves"
was measured and was false), and two engine suites had pinned the old sheet's
numbers and moved with the fix: suite 1213's reverted heading is now 2em of
its inherited font where the fixed 28px had made the parent invisible, and
suite 1229's page now pins the margins its own comment deferred to this step.

Still open in the row: the lines and colours of `u`, `ins`, `s`, `del`,
`mark`, `a[href]` and `code` (step 4), `hr`'s border (step 5), and two gaps
no step names yet — `center` does not centre and `q` has no quotation marks
(noted in the task), and `xmp`/`plaintext` are still inline in layout where
the standard's sheet makes them blocks, alongside `fieldset`'s groove border.
