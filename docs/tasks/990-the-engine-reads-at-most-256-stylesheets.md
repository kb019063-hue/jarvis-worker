# ~~The engine reads at most 256 stylesheets: a page with more has no rule, and no generated box, after the 256th~~ **Done in Phase 1107** ([phase](../phases/1107-the-engine-reads-every-stylesheet-a-page-has.md), [finding](../findings/1107-a-count-of-sheets-was-never-the-bound.md))

**As it stood:** a page with 300 `<style>` elements, one rule each — `#h0
{height:50px}` to `#h299 {height:50px}` over `div {height:20px}` — gives every
`div` a height of 50px in Chromium 158.0.8127.0 and the first 255 of them here;
the 256th and those after it are 20px high, in `getComputedStyle` as in the
layout. `kMaxTotalSheets = 256` in `DocumentStyles::build_resolver`
(`src/css/DocumentStyles.cpp`) stops the walk of the document at the 256th
sheet, and the adopted sheets after it. The constant has stood since Phase 36,
and no test or document names it. Measured on 11 December 2026 on this pull
request's head and on `main`.

It matters to a page that tries a phase: the landing session's page of 11
December puts one `<style>` element a case, so its cases after the 255th have
no generated box in either engine. 341 of the 596 lines this pull request
leaves wrong on that page are those cases, and are as wrong on `main`.

**Done in Phase 1107:** `kMaxTotalSheets = 256` in
`DocumentStyles::build_resolver` is a count of sheets, and the cost it was
meant to stop is the CSS text: 300 sheets of one rule each are 300 rules, which
one sheet of 300 rules parses faster. The bound is now
`kMaxStylesheetBytesPerDocument` — 8 MiB of author CSS text per document, in
however many `<style>`, `<link>` and `xml-stylesheet` elements it comes — and
the walk stops when the sum passes it, the adopted sheets included. Nothing
about the CSSOM changes (`document.styleSheets` was never capped), and a
document past the bound keeps the sheets it read first, as before. The suite is
`tests/suites/1107-a-page-reads-every-stylesheet-it-has.cpp`: 300 `<style>`
elements, one rule each, and `#h256` and `#h299` read `50px` through
`getComputedStyle` **and** through `getBoundingClientRect`, where they read
`20px` before.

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
