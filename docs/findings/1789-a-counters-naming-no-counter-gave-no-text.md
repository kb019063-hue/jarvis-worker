# Finding 1789 — a `counters()` naming no counter gave no text

**Phase 1789.** `eval_counters_function` in `src/css/StyleResolver.cpp`
answered a `counters()` whose name is in no scope with the empty
string, while `eval_counter_function` beside it — reading the same
scope map — rendered the value 0, formatted in the style asked. So
`content: counter(cup)` laid out its `0` and took a line, and
`content: counters(cup, ".")` laid out nothing: the block generated
box was 0px high, the inline one left its host line-less, an
inline-block one measured 0px wide, and the used-size reader
answered `300px`/`0px` where Chromium 158.0.0.0 answers
`300px`/`12px`.

The measurements that pin the semantics are widths, because heights
alone cannot tell a rendered value from an empty run that happens
to form a line. In Chromium an inline-block generated box of
`counters(cup, ".")` with no such counter is one glyph wide —
9.64062px at `font: 16px/12px monospace`, 10.1875px in serif —
digit-for-digit its `counter(cup)` and its literal `"0"` in both
faces, where `content: ""` measures 0px; with an `"x"` beside it
the width is two glyphs, on either side. And styled as `none` the
value measures nothing (`300px`/`0px` as a block, in both engines),
which an empty-but-lined run would not do. So the browser renders
the nonexistent-counter value — 0 in the asked style — exactly as
`counter()` does; the task row's earlier wording, that such a
`counters()` "makes no text", was wrong, and is corrected by this
phase. The genuinely empty evaluations beside it (a missing
`attr()`, a depth-0 `close-quote`) take no line in either engine
and are unchanged.

History, because it explains the shape of the mend: Phase 1655
fixed this same bullet on 30 December 2026, with an ordered-scope
evaluation beside it. Its lot was merged and then reverted whole
(`3cd387b45`) for an unrelated sanitizer failure in another pull
request, and the files — fix, suite and write-ups — went back with
the lot. What returns here is the absent-name rendering only: the
kept-empty-text half of Phase 1655's work is already on `main`
(Phase 1751 kept evaluated-empty generated text for the reader on
its way to `close-quote`), so the reader answers the restored
value's size with no further change, and a `none`-styled
`counters()` still answers `300px`/`0px` rather than `auto`.
