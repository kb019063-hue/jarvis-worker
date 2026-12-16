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

**Done in Phase 1107:** the count of 256 in `DocumentStyles::build_resolver`
was neither the bound a hostile page needs nor the bound a big one needs, and
it cut a page whose CSS is one small `<style>` per case at the 256th case while
a page with the same rules in one sheet read in full. It is now
`kMaxCascadeSheets = 2^20` — a count still, so that no sheet can starve the one
after it, and far above what any document has — and the cascade reads every
sheet the document has, the adopted sheets included. A document-wide 8 MiB byte
budget was tried first and lost a case (an 8 MiB comment before a small sheet
dropped the small sheet's rule; found by Junco's trial of that head), which is
why the bound did not become a sum. What bounds a document's fetching is
`StyleSheetCache::kMaxExternalFetches`. The suite is
`tests/suites/1107-a-page-reads-every-stylesheet-it-has.cpp`: 300 `<style>`
elements, one rule each, read through `getComputedStyle` **and**
`getBoundingClientRect`, plus a big-sheet-then-small-sheet case.

The same suite holds the mend the landing session's 13 December return asked
for: a sheet the CSSOM has written to is what the layout applies. `disabled`,
`deleteRule`, a declaration through `rule.style`, `textContent = ""` and
`remove()` each run on a fresh page whose `<style>` is the 257th, and each is
read back through `getComputedStyle` and `offsetWidth` — eight cases, all of
which the layout disagreed with the script about before this phase.

It holds the 14 December return as well: the record of a written sheet ends
when the browser's sheet does — the element's children change (text set, a node
added, a text node's data written), or the element leaves a document or enters
one — and the layout reads the element's text afterwards, as `main` does. Nine
`LifetimeCase`s run the writes and then-steps of the landing session's `tx`
page on fresh pages, including the three the browser does *not* end the record
on (`innerHTML`, the element's own `disabled`, a `type` that is not CSS).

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
