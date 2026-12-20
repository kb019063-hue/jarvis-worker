# Finding 1249 — a generated box's used size was not answered for counter, quote or `var()` content, nor for `pre-line` text

**Status: fixed** for the contents the row names: `counter()`, `counters()`,
`open-quote` and `var()` in a list of text components, and for text whose
newlines are preserved. What is left is what the phase found and did not do:
a `counters()` that names no counter makes no line in the engine's layout,
a `close-quote` with no `open-quote` before it is painted by the engine and
not by Chromium, a list with a `url()` or an alternative text in it is not
answered, and the computed `content` of a list with a `var()` in it is still
not read.

**Severity:** `getComputedStyle(el, "::before").width` and `.height`
answered `auto` for a block-level generated box whose `content` is
`counter(c)`, `counters(c, ".")`, `open-quote`, `"a" counter(c) "b"` or
`var(--x)`, where Chromium 158.0.0 answers `300px` and `12px`; with
`width: 50px` the height was still `auto`. And `content: "a\A b";
white-space: pre-line` answered `12px` where Chromium answers `24px`. The
layout had the box and the text, and kept neither: a generated box has no
node, and the reader works the size out from the box's computed style.

**Found by:** the landing session's task row, measured on 9 December 2026 on
`a7a3bcee`; the row was open on `main` (`66cf073b`) when this pull request
claimed it. This is that pull request.

**What changed:** with Phase 1247's `pre-line` slice of the row landed on
`main` beside it, the layout keeps the text it put in each of an element's
two generated boxes (`Element`'s `Rare`, written by `generated_box` in
`src/layout/LayoutTree.cpp`), and `generated_box_text` in
`src/js/DomStyleBindings.cpp` reads a list that holds a counter, a quote
keyword or a `var()` from there -- when the layout made a box with text in
it and every component of the list was a text component, which
`evaluate_content` now says. The line count breaks at every preserved
newline, and the newline that ends the text opens no line. The phase is
[`docs/phases/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.md`](../phases/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.md).

**Measured:** against Chromium 158.0.0 on 19 December 2026, beside the
binaries of `66cf073b` and of `main` `84a0939c`, on the suite's page of 48
hosts. On the head, which has `84a0939c` merged in, 48 of 48 rows answer as
Chromium; on `66cf073b` 38 of the 48 rows differ from Chromium and are
mended, on `84a0939c` 25 do, 10 and 23 are the same, and none is lost. The
13 rows between the two are `pre-line` heights, which Phase 1247 mended on
`main`. `make -j2 test` is 1114 suites with the cross-origin suite's 114
checks.
