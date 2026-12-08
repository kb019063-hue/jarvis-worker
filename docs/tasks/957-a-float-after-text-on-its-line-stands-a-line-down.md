# A float that comes after text on its line stands a line down and the text after it wraps, and since Phase 940 that reaches a floated `span`, link or inline-block too; an absolutely positioned element with no offsets stands at the start of its line

Phase 940 (#940, Junco) was merged by its agent on 8 December 2026 at 08:32
UTC with no watch on. It gave an out-of-flow `display: inline` element a box
(row 887). Tried afterwards by the landing session in Chromium 158, it lost
cases that `main` had right; they are in the two tables below. Its line is
in #940 and on the board (8 December); it had no answer by the next watch.

**It was not reverted, and should not be.** The landing session recommended
reverting it and the person agreed; then the revert itself was tried
(8 December, 16:28 UTC, `main` at `5ada25f` against `main` with
`git revert -m 1 c9160eaa`), on a page of 22 common shapes and 54 words,
asking where each word is painted. With the revert a floated or absolutely
positioned `span`, link, `em` or `label` that stands beside text on its
line **is not painted at all**: 16 of the 54 words are missing from the
paint, among them `<span style="float:left">` at the start of a line, a
label floated left before its field, a badge
`<span style="position:absolute; right:0; top:0">` (before Phase 940 such
an element had no box: `getBoundingClientRect` gave `0 0 0 0`). With
Phase 940 all 54 are painted, and 38 where Chromium paints them; with the
revert 35. A word a line too low is better than a word that is not there.

What is wrong now is one older fault, which a floated `div` had before
Phase 940 and has still, and which Phase 940 let reach the elements it
blockified.

**A float after text on its line.** Each line in a block 300px wide,
`font: 10px/12px monospace` (a letter is 6px wide); where the word is
painted, left and top, in whole pixels from the block's corner.

| the line | Chromium 158 | `main` |
| :--- | :--- | :--- |
| `a0 <span style="float:right">F0</span> b0` | `F0` at 288 0, `b0` at 18 0 | `F0` at 288 12, `b0` at 0 12 |
| `a3 <span style="float:left">F3</span> b3` | `F3` at 0 0, `a3` at 12 0, `b3` at 30 0 | `F3` at 0 12, `a3` at 0 0, `b3` at 12 12 |
| `a4 <a href="#" style="float:right">F4</a>` | `F4` at 288 0 | `F4` at 288 12 |
| `<li>a10 <span style="float:right">F10</span></li>` | `F10` at 282 0 | `F10` at 282 12 |
| `a14 <span style="float:right; display:inline-block; width:40px">F14</span> b14` | `F14` at 260 0, `b14` at 24 0 | `F14` at 260 12, `b14` at 0 12 |
| `a21<br>b21 <span style="float:right">F21</span> c21` | `F21` at 282 12, `c21` at 24 12 | `F21` at 282 24, `c21` at 0 24 |
| `a15 <div style="float:right">F15</div> b15` (so before Phase 940 too) | `F15` at 282 0, `b15` at 24 0 | `F15` at 282 12, `b15` at 0 12 |

A float that fits beside the text already on the line goes on that line, at
its edge, and the text before it moves over for a left float; the text
after it stays on the line. Here the float goes below the line and the text
after it starts a new one. A floated image is right (`a17 <img
style="float:right" width=20 height=20> b17`), and so is a float that comes
first on its line (six shapes of the page).

**An absolutely positioned element with no `top`, `left`, `right` or
`bottom`, among text.** Its box, left top width height, from the block's
corner.

| the line | Chromium 158 | `main` |
| :--- | :--- | :--- |
| `one <span style="position:absolute">A</span> two` | 24 0 6 12 | 0 0 6 12 |
| `one <span style="position:absolute; display:inline-block; width:20px; height:20px"></span> two` | 24 0 20 20 | 0 0 20 20 |
| `one <div style="position:absolute; width:20px; height:20px"></div> two` | 0 12 20 20 | 0 0 20 20 |
| `x<span style="position:absolute; display:table-cell; width:50px; height:30px">ab</span>y`, and the same with `position:fixed` | 0 12 50 30 | 0 0 50 30 |

One that was inline-level stands where it would have stood on the line,
after the text before it; one that was a block, or a table cell, stands
below the line. Here each stands at the line's start. The first two were
wrong before Phase 940 too; the last two it lost.

**Still open:** both tables. The pages are in #940 (the notes of
8 December).
