# The engine reads at most 256 stylesheets: a page with more has no rule, and no generated box, after the 256th

**Done in Phase 1230** ([phase](../phases/1230-a-document-reads-all-its-stylesheets.md),
[finding](../findings/1230-the-256th-sheet-was-the-last-one-read.md)): the
walk reads every sheet a document has. `kMaxTotalSheets = 256` in
`DocumentStyles::build_resolver` (`src/css/DocumentStyles.cpp`) stopped the
walk of the document at the 256th sheet, and the adopted sheets after it, so a
page of 300 `<style>` elements — `#h0 {height:50px}` to `#h299 {height:50px}`
over `div {height:20px}` — gave every `div` 50px in Chromium 158.0.8127.0 and
the first 255 of them here, the rest 20px high, in `getComputedStyle` as in
the layout. The constant has stood since Phase 36, and no test or document
named it. Measured on 11 December 2026 on this pull request's head and on
`main`; fixed and re-measured on 19 December 2026.

It mattered to a page that tries a phase: the landing session's page of 11
December puts one `<style>` element a case, so its cases after the 255th had
no generated box in either engine. 341 of the 596 lines that page leaves wrong
are those cases, and were as wrong on `main`.

The script-facing cascade was never bounded — `style_elements_of`
(`src/js/DomStyleBindings.cpp`) takes every style element — so the two
cascades disagreed about a page of this shape: the computed reader said 50px
and the painted box said 20px. The fix is in the layout's walk; the script's
needed nothing.

**Still open:** nothing. What a document's CSS *costs* is a different matter,
bounded where it is actually spent: `StyleSheetCache`'s `kMaxExternalFetches`
(128 fetches of a bounded size each). An inline `<style>`'s text is in the
document before any CSS is parsed, so reading it costs a parse and no fetch.

## Files

`src/css/DocumentStyles.cpp` (`build_resolver`, `kMaxTotalSheets`),
`tests/suites/`

## Described in

HTML, the `style` element (a document may have any number of them);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on 11 December while the pages of this phase were widened: a page with
one `<style>` a case laid out no generated box after its 255th case, which a
page with one `<style>` for all of them did. A layout that parses every sheet
of a document at once may want a bound of its own; Chromium has none, and the
page of 300 sheets above is read in full by it.
