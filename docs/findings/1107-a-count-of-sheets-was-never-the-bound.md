# Finding 1107 — A count of sheets was never the bound a page needed

- **Phase:** [1107 — The engine reads every stylesheet a page has](../phases/1107-the-engine-reads-every-stylesheet-a-page-has.md)
- **Task:** [The engine reads at most 256 stylesheets](../tasks/990-the-engine-reads-at-most-256-stylesheets.md), row 125
- **Date:** 2026-12-13

## Root cause

A bound that measured the wrong thing, and a second reader of the same page
that had no bound at all.

`kMaxTotalSheets = 256` was a count of `<style>` elements, `<link>`s and
`xml-stylesheet` processing instructions, and the walk of the document stopped
when it reached it. Nothing about CSS is linear in that number: 300 sheets of
one rule each are 300 rules, which one sheet of 300 rules parses faster. The
count was there to stop a hostile page, and the cost it was meant to stop is
the text — the parser's work and the stored rules — so it stopped the wrong
pages and let the big ones through.

The second reader is the one that made the defect quiet. `getComputedStyle`
does not read `DocumentStyles` for a page's own sheets: `style_elements_of`
and `sheet_of` in `src/js/DomStyleBindings.cpp` walk the tree themselves and
parse every `<style>` and `<link>` they find, with no count and no cap. Two
readers of one page therefore had two different ideas of which sheets exist,
and it went unnoticed because they usually agree: only a page past the 256th
sheet could tell them apart, and no test had one. A cap on one reader and none
on the other is worse than either, since whichever answer the test asks for,
the other reader still has the other one.

## What made it visible

The landing session's pages of 10 and 11 December put one `<style>` element a
case, to keep a case's CSS out of its neighbour's. The cases after the 255th
had no rule. 341 of the 596 lines #990 left wrong on the 11 December page were
that, and were as wrong on `main`.

## The fix, and the fix that was wrong first

**The byte budget.** The first attempt bounded the document's CSS *text* — 8
MiB summed over the document, in however many `<style>`, `<link>` and
`xml-stylesheet` elements it came. It read the 300-sheet page, and it was
still wrong: Junco's trial of that head lost 2 of 8 readings on a document
whose first sheet is an 8 MiB comment and whose second is
`#target { color: rgb(7,17,27); width: 77px }`. The comment spent the whole
budget, so the rule after it was never parsed — `784px` and `784` where `main`
and Chromium both say `77px` and `77`. A budget summed over a document makes
every sheet a bid against every other, and one oversized sheet starves all of
them. The old count of 256 never did that, and a bound that makes one case
worse than the thing it replaces is not a fix.

**What the bound was for.** Two jobs, and the count did neither:
stopping a *hostile* document, and stopping a *large* page. The first is a
fetching problem — a `<link>` or an `@import` is a network round trip of
unbounded response size, already bounded here by
`StyleSheetCache::kMaxExternalFetches` (128 fetches) and by the loader's own
response limits. The second was never real: an inline `<style>`'s text is
already in the document's memory before any CSS is parsed, so reading it into
the cascade costs one parse, and the parse is linear in text the document
already paid for. 100,000 tiny `<style>` elements (2.9 MB of markup) lay out
here in 0.36 s.

**The fix.** `kMaxCascadeSheets = 2^20`: a count, so that nothing that sums
over a document can starve the sheet after it, and high enough that no
document meets it. The cascade reads every sheet the document has.

The number is a choice, not a measurement, and it is written down here with its
reason so the next person can change it knowingly. The 256 had no such note,
which is why it survived from Phase 36 to here unexamined.

## The second reader had a second idea of the sheet, too

Raising the count exposed what the count had been hiding. The layout's cascade
reads a `<style>` element's *text* (`el.text_content()`); `getComputedStyle`
reads the CSSOM's own `ParsedSheet`. Two readers, and they agree only as long
as no script writes. The first CSSOM write makes them disagree: `sheet.disabled
= true` was applied by `getComputedStyle` and not by the layout, `deleteRule`
and a declaration written through `rule.style` likewise, so `offsetWidth` and
`getComputedStyle().width` gave different answers about one box. Before the
count was raised, the write had to be past the 256th sheet to be visible at
all, which is why no test had caught it and why reading every sheet is what
found it.

The fix is a record of the CSSOM's sheet per owning element
(`Document::ScriptSheetState`), made by every CSSOM write and read by
`DocumentStyles::build_resolver` in place of the element's text. Four things
about it are the lesson:

- **The record's `disabled` must come from the setter that means it.** The
  first version carried the recorded `disabled` forward on every write, so a
  sheet switched off and then written through `rule.style` stayed off — and,
  worse, a `disabled = false` that followed a rule write did not turn it back
  on, because the rule write had already written `true` back. The flag is now
  written only by the `disabled` setter; every other write keeps what is
  recorded and asks the record, not the sheet, what that was.
- **A record must not own what it is a record of.** Keeping a
  `shared_ptr<Element>` in the map meant a page that wrote a rule into 20,000
  styles and dropped them could never free one. The owner is weak, the entry is
  reaped for departed elements every 256 writes, and `script_sheet_state_of`
  refuses an entry whose element has gone, so a new element at a recycled
  address is never taken for the old one.
- **A per-write linear scan is a quadratic page.** Finding the element's entry
  by walking a vector, and sweeping that vector on every write, made 20,000
  writes take 16 s; a hash keyed by the element pointer and a sweep every 256th
  write make it 0.44 s.
- **A record must not be made eagerly.** The next version wrote the whole sheet
  back to CSS at every write, and the landing session's trial of it (14
  December) found 2,000 `insertRule`s into one sheet taking 7.8 s where `main`
  takes 9 ms and Chromium 3. A write that changes one rule must not cost the
  sheet: the record now names the sheet and the realm, and the text is made
  once, when the layout next reads, and only if a write has reached it since.
  On this head the same four rows are 9, 11, 21 and 42 ms against `main`'s 6,
  5, 8 and 21 (Chromium 3, 3, 3 and 13) — the mend is linear in the writes, and
  the sheet's size does not enter.
- **A record must not outlive the sheet it is a record of.** The landing
  session's `tx` page (14 December) found the record speaking for an element
  whose sheet the browser had already ended: new text, a node appended, a text
  node's data written, or the element taken out of the document and put back,
  and the browser makes a new sheet from the element's text while the layout
  kept reading the record — 90 of the page's 869 lines. The record now ends on
  the tree's own notifications (children changed, character data changed,
  connected/disconnected), after which the layout reads the element's text as
  `main` does. Three writes the browser does *not* end it on are the other side
  of the same rule, each held against the browser's answer: `innerHTML` (the
  browser keeps the CSSOM sheet, so the drop is suppressed for the length of
  the write), the element's own `disabled` (the browser reflects it into the
  sheet's `disabled`, switching the sheet off and on while the record stays),
  and a `type` that is not CSS (no sheet in the browser, so a removal and
  re-insertion leaves the written rules alone).

The layout also had to stop handing back a layout it had already built.
`ensure_layout` compared the tree version only, and a CSSOM write leaves the
tree alone; `Document` now counts those writes and the freshness test compares
both.

## What did not change

- `document.styleSheets` and `cssRules`: the CSSOM was never capped, and the
  suite now asks for the 301st sheet's rule so that it stays that way.
- A document past the bound keeps the sheets it read first — a stop, not a
  refusal, as the count was.
- `@import` depth (4) and the external fetch budget (`kMaxExternalFetches`,
  128) are separate bounds on separate things and are untouched; they are what
  bounds a document's fetching now that the cascade's count does not.

## The lesson this pull request earned four times

A bound has to measure the thing that costs, and it has to be *per item*, not
per document, or it becomes a way for one item to deny the others — and a
record of what a script did has to be *about* the thing, not a second, staler
copy of it that owns it. The first
attempt here fixed the count's blindness (sheets are cheap, text is what is
parsed) and introduced the opposite defect (one sheet's text denies the next
sheet). The trial found it in 8 readings because it asked the boundary
question directly instead of the middle of the page. And the cost of a record
is the cost of the change that makes it, not of what it records: writing a
sheet out at every write made a cheap edit expensive, which is the same mistake
as the byte budget, one layer down.
