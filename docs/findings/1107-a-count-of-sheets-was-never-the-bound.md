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

## The fix, and why bytes

```cpp
constexpr std::size_t kMaxStylesheetBytesPerDocument = 8u * 1024u * 1024u;
```

The counter becomes the sum of the CSS text the resolver took, and the walk
stops when the sum passes the bound rather than when the number of elements
does. This is the measure the cost actually has: the parser and the rule index
are linear in text, so 8 MiB is 8 MiB whether it arrives as one `<style>` or
as three thousand. A hostile page is still stopped, at a bound far above any
real page (the largest sheet in this repository's own corpora is a few hundred
kilobytes).

The number is a choice, not a measurement, and it is written down here so that
the next person can change it with its reason in front of them rather than
finding it as a constant in a function. The count of 256 had no such note,
which is why it survived from Phase 36 to here.

## What did not change

- `document.styleSheets` and `cssRules`: the CSSOM was never capped, and the
  suite now asks for the 301st sheet's rule so that it stays that way.
- A document past the bound keeps the sheets it read first — a stop, not a
  refusal, as the count was.
- `@import` depth (4) and the external fetch budget (`kMaxExternalFetches`,
  128) are separate bounds on separate things and are untouched.
