# Finding 1751 — a `close-quote` at quote depth 0 painted, and `quotes` was not read

**Phase 1751.** `evaluate_content` in `src/css/StyleResolver.cpp`
answered both quote keywords with a straight `"`, whatever the
depth and whatever the page's `quotes` property said:
`open-quote` and `close-quote` alike appended `"`,
`no-open-quote`/`no-close-quote` appended nothing, and the depth
CSS Generated Content 3 §2.4 defines — the document's, moved in
layout order across generated boxes — did not exist anywhere. No
`ComputedStyle` field stored the pairs and no cascade branch read
the property, so `quotes: "AA" "B"`, `quotes: none`, and a lone
`close-quote` at depth 0 all painted the same straight quote.
`getComputedStyle(el, "::before")` read back the declared `quotes`
correctly the whole time (the script reader had its own
normalisation); only the paint never looked.

Three measurements on Chromium 158.0.0.0 pinned the semantics the
fix implements. First, the depth is the document's, not the
element's: an `open-quote` in one block and a `close-quote` in the
next both paint, and a second lone `close-quote` paints nothing
again. Second, the depth clamps at 0 rather than going negative —
four `close-quote`s from depth 3 paint exactly three glyphs — and
under `quotes: none` the depth still moves: an `open-quote`/
`close-quote` pair under `none` inserts nothing, and a following
`close-quote` closes an earlier open. Third, `quotes: auto` paints
the curly pairs: in a proportional font Chromium's `open-quote`
measures 8.297px, digit-for-digit its literal U+201C and not its
U+0022 (7.359px), so the initial pairs are `“`/`”`, `‘`/`’`.

One knock-on: the used-size reader (Phase 1249) answers a generated
box's size from the text the layout kept, and the layout kept none
when the evaluated text was empty. A depth-0 `close-quote` box
therefore read `auto`/`auto` once it stopped painting — closer to
Chromium's `300px`/`0px` than the old `300px`/`12px`, but still not
it. The layout now keeps the evaluated text even when empty, the
same keeping Phase 1655 asked for `counters()` lists that evaluate
to nothing.
