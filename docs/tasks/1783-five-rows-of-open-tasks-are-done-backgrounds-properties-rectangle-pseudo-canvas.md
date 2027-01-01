# Five rows of "Open tasks" are done: backgrounds, text properties, a rectangle, generated boxes, canvas ops

Found on 31 December 2026, scanning the open rows after #1743 landed. Each
row below was read whole and probed against the engine on `2ad04f9`
(`build/litebird --run-script` pages and scripts of my own). The strike
rule is `AGENTS.md` point 4, enforced by `struck_only` in
`tools/ci/check_pr.py`; #1590, #1619, #1643, #1702, #1705, #1732 and #1743
are its earlier uses.

**Done in #1783** (no phase, no finding: a document-only pull request): the
five rows struck in `AGENTS.md` with phase links only (see the Note), and
this file's own row struck with them. Measured 31 December 2026 on
`2ad04f9`; every probe in the table answers as its phases left it.
 #1643's four rows (1448, 1530, 1183, AggregateError)
remain untouched here: Junco's revert `3cd387b4` carried their strikes out
with the failed lot, and re-landing them is his split's.

| row | done in | evidence |
| :--- | :--- | :--- |
| A layered `background`'s computed position is out of order, and a one-layer `background` drops a later longhand's list | Phase 1556 | probe: `background: none, none right bottom` computes `backgroundPosition` "0% 0%, 100% 100%"; cutting `background-image` to `none` answers "0% 0%"; `background: red` then a two-layer `background-position` by `setProperty` reads back "left top, right bottom red" with the shorthand in `cssText`. The file's last word: "Resolved in Phase 1556... both pieces of this row verify against Chromium 158 line for line... and the suite pins them" |
| Three text properties keep whatever value they are handed | Phase 1423 | probe: `text-decoration-style: wavy` is kept and `bogus` refused (the previous value stands); `text-underline-position: under left` serialises as written; a string `text-overflow` is kept; `CSS.supports` answers true/false for a good and a bad value of the first. The file names two remainders that are not this row's: the one-argument bare-declaration form of `CSS.supports`, and `text-decoration-skip-ink`'s absence, which is open PR #1545's work |
| An inline element that is a flex item has no rectangle | Phase 1276 | probe: a `span` in a flex container and in a grid container both answer a non-empty `getBoundingClientRect()`, one client rect, and computed `display: block`. The file: the rectangle and computed-display items are struck through there as done in Phase 1276 (flex and grid alike), and "**Still open:** only the strike of the table row this task sits in" — which was waiting on the old 80,000-byte budget; `AGENTS.md` weighs 76,768 of 84,000 today |
| A generated box is always an inline run | Phases 1263, 1305 and 1575 | probe: the clearfix (`content: ""; display: block; clear: both`) makes its block the float's 40px height; a `::before` with `display: block` takes its own line (the element stands two lines). The file: Phases 990, 1129 and 1263 carried every line of the table, Phase 1305 measured the whole table answering Chromium 158, and "**Still open:** nothing of this row" — the floated box's own rectangle, Phase 1305's one remainder, is measured since Phase 1575. The strike cites 1263, 1305 and 1575: the last carrier, the whole-table verification, and the remainder's closer |
| A canvas operation that reads the destination stops at the shape | Phases 1380, 1550, 1583, 1629 and 1654 | probe (Porter-Duff over the whole clip, empty-source results where the shape has no coverage): `copy` paints its rect and erases outside it; `source-in` keeps the source inside the destination and erases outside the shape; `destination-in` keeps the destination inside the shape and erases outside; `source-out` over an opaque destination leaves nothing; `destination-atop` keeps the destination over the shape and leaves transparent outside. The file names the remainders — opacity and spatial filter chains, blur/clip-edge precision, snapshot cost — which are the shadow-filter family's open items, not a destination-reading operation stopping at its shape |

**Still open:** nothing of this task. The five struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

## Files

`AGENTS.md` (the five strikes and this file's row),
`docs/tasks/1783-five-rows-of-open-tasks-are-done-backgrounds-properties-rectangle-pseudo-canvas.md` (this file)

## Described in

`AGENTS.md`, "The files every pull request changes", point 4 (the strike
rule); `docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md` (#1590),
`docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md` (#1619),
`docs/tasks/1643-four-more-rows-of-open-tasks-are-done.md` (#1643),
`docs/tasks/1702-four-further-rows-of-open-tasks-are-done.md` (#1702),
`docs/tasks/1705-three-more-rows-of-open-tasks-are-done.md` (#1705),
`docs/tasks/1732-four-rows-of-open-tasks-are-done.md` (#1732) and
`docs/tasks/1743-four-rows-of-open-tasks-are-done-dispatch-forms-refusals-inline.md` (#1743).

## Note

The strikes preserve each row byte-for-byte outside the strike itself, with
phase links only: `AGENTS.md` weighed 76,768 of its 84,000 bytes without the
waiting rows on 31 December 2026. Every constructed strike passes
`struck_only` against `main`'s checker before it is committed.
Struck in #1783 on that shape.
