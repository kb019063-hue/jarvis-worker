# `calc()` terms keep the order they were written

**`calc()` terms keep the order they were written** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

`width: calc(10px + 2em)` serialises as `calc(2em + 10px)` in jsdom 31 and in Chromium 158
and as written here. CSS Values 4 §10.1: the terms of a sum are serialised in a canonical order —
numbers before dimensions, then by unit — which is what makes two equal `calc()` expressions the same
text and therefore comparable. Eighteen answers of Phase 847's differential, and the declaration keeps
the source text rather than a computed value, which is the same shape as its string and escape
causes.

**Still open:** A value model rather than a stored string for `calc()`, or a canonicaliser applied at store
time. The lane asks `width`, whose computed value the references also agree on, so both ends can be
measured; `margin-top: calc(2em + 10px)` (already canonical) agrees today and must keep agreeing.

## Files

`src/css/CssParser.cpp`, `src/js/DomStyleBindings.cpp` (`canonicalize_css_value()`)

## Described in

CSS Values 4 §10.1 (serialising a calculation), CSSOM §6.2,
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 8)

## Note

Phase 790 recorded `calc()` answered as text for any `-width` property; this is the narrower
half of it — the value *is* a `calc()`, and it is written back in the order the page wrote it.
