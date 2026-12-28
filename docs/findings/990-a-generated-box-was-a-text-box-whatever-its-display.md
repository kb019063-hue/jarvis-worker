# Finding 990 — a generated box was a text box whatever its `display`

**Severity:** every block-level `::before` and `::after` box was laid out as
inline text in its originating element's line, so the element's height did
not count it. `#e::before { content: "x"; display: block }` on
`<div id=e>one</div>` was `12px` high here and `24px` in Chromium
158.0.8127.0; with `height: 30px` on the box `12px` against `42px`, with
`margin: 5px` `12px` against `29px`. A box with `display: inline-block` was
not an atomic inline either: the element was `21.7119px` high where Chromium
gives `12px`. A generated box with a height, a margin, a padding, a border, a
width or a `clear` — the clearfix every float layout uses — did nothing its
`display` promised, on `main` (`a7a3bcee`) as with Phase 930, which reads the
box's computed style and left the layout alone.

**Found by:** the landing session, on 8 December 2026 at 19:56 UTC, measuring
`getComputedStyle(el, "::before")` against Chromium 158 for Phase 930; it
became a row of its own, which this pull request claimed on 9 December.

**What changed:** `generated_run` in `src/layout/LayoutTree.cpp` is
`generated_box`: the pseudo-element's computed `display` now decides what is
built. An inline box is the text box of Phase 215. Any other is a box of its
own, with no node — a table, a table row, a table cell, a flex container, a
grid container, else a block box — with its text as a text node inside it,
laid out by the white-space rules a text node of an element follows. An empty
`content` is a box with no text in it, which a new file-local
`content_generates_box` tells from `normal`, `none` and a value made only of
the items Phase 364 ignores. The boxes are appended where they were, the
`::before` box before the element's children and the `::after` box after
them, and the document is untouched.

**Sent back, and what changed then:** the landing session sent the pull
request back on 10 December 2026 at 00:28 UTC. On a page of its own of
2,100 cases `main` was as Chromium in 939 and this branch in 1,629, with 15
lost. A generated box had its element's whole style, padding and border
included, where it inherits only what inherits (CSS Pseudo-Elements 4 §2);
a float that followed inline content was placed below the run, so that an
`inline-block` host stood on its bottom margin edge; an automatic table
stopped at its columns' min-content widths, so that a cell's own line did
not fit in the cell; a float's width was not counted in the width of the
box that shrinks to fit around it; and an empty float took up to 120px of
its containing block. The five are mended: the branch is as Chromium in
1,844 of the 2,100 cases with none lost, and in 730 of 1,530 on a second
page with the hosts that session asked for, where `main` is in 327.

**Sent back a second time, and what changed then:** the landing session sent
the pull request back again on 10 December 2026 at 04:01 UTC: a page of
4,368 hosts lost 33 cases at the head `0fce365`. Six things were wrong, each
on plain elements as much as through a generated box: raw text in a flex
container was a flex item laid out as a bare text box; a percentage width
counted as a length in the intrinsic sizes; an `inline-block` of
`width: auto` took the widest of the lines it had wrapped; a relative offset
counted in the baseline of an inline-block and in the union of a split
inline box; a float ended the inline run it stood in; and a block's top and
bottom margins collapsed in a vertical writing mode. With the six mended the
branch is as Chromium in 18,784 of that page's 21,840 cases with none lost
(`main`: 14,182), and in 25,798 of 30,870 on a page widened to 21 kinds of
host (`main`: 20,070).

**Sent back a third time, and what changed then:** the landing session sent
the pull request back again on 11 December 2026 at 06:55 UTC: on a page of
440 hosts the head `88f5ed5` lost 9 readings that `main` has as Chromium has
them — a flex host and an inline-flex host whose `::after` is `display:
inline` with padding and a border were 26px high where both have 32px. An
inline generated box in a flex container was not blockified into an item of
its own, and an empty one was not generated; a grid container and a column
flex container took the sum of their items for their intrinsic width. With
the three mended the branch is as Chromium in 2,045 of that page's 2,641
lines with none lost (`main`: 1,786), in 23,586 of 28,981 on a page of 4,830
hosts with both pseudo-elements (`main`: 19,095) and in 11,318 of 18,401 on
a page of 2,300 plain elements in the place of the generated box (`main`:
11,157).

**Measured:** the four numbers of the row are Chromium's — `24px`, `42px`,
`29px`, `12px`, against `12px`, `12px`, `12px` and `21.7119px` on the merge
base `a7a3bcee`. `tests/suites/990-a-block-level-generated-box-is-in-the-elements-flow.cpp`
holds 99 elements to Chromium 158 with 1386 answers, 60 of the boxes over
their whole row; the first probe page's 30 rows all differed before the
change and 20 do after it, none for a reason of the generated box. The
suites 930 (402 answers), 364, 385 and 799 pass unchanged, `make test` is
955 suites with the cross-origin suite's 114 checks, and on the head this
pull request ends on `make reference-diff` has 0 of 308 boxes disagreeing,
`make reftests` 363 of 502 pairs agreeing with the ledger's 139 exact — one
pair fewer than `main`'s 140, which the change fixed — `make wpt` 9570/9824
with 0 unlisted, the four computed-style ledgers exact (13, 7, 7 and 0
disagreements) and `make diff-selectors` 0 of 5542; the suite passes in the
sanitizer build as well. What the probes found beside the task is nineteen
rows under the task's, each wrong on plain elements as much as through a
generated box but one.
