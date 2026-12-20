# Finding 1175 — a relative box kept the flow's place

**Status: fixed.** A box with `position: relative` is moved by its insets
whether it is a block, a float or an inline box. What is left is `main`'s own
and written in the phase's "What is still open": a relatively positioned
inline-block is not moved by its own insets, and an inline box's vertical
padding and border do not reach its rectangle.

**Severity:** a floated box and an inline box with `position: relative` were
painted, and measured by `getBoundingClientRect`, where the flow put them:
`left: 300px; top: 40px` read `0, 0` for both, where Chromium 158 reads
`300, 40`. Anything a page aligns with a relative offset — a floating badge, a
superscript, a label nudged off its line — was consequently in the wrong
place, and a script that measured it got the flow's place back. The block
case, and every page that uses no relative float or inline box, is untouched:
the sixteen pages of `examples/` render byte-identical BMPs.

**Found by:** Whimbrel on 16 December 2026, while measuring Phase 1156 (an
absolutely positioned box has no float; pull request 1156), on a page of its
own making. `main` at `97d3ec4` and that pull request's head answered alike,
so it is older than both. It filed the row whose file is
`docs/tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md`.

**What changed:** CSS 2.1 §9.4.3 keeps the box's place in the flow and moves
what is painted of it, and CSSOM View §6 measures it there. `relative_insets`
(`src/layout/LayoutBox.cpp`) reads the rule once over the same `used_insets`
the block path uses. Both float branches — `layout_block`'s and the inline
formatting context's — apply it after the float is placed and its band made,
so no line, no band and no word beside it moves. The inline formatting
context's line pass moves each fragment by the sum of its inline ancestors'
offsets after alignment and bidi rewriting and before an inline-block takes
its place from its fragment, so a span inside a moved span moves twice and an
inline-block inside one moves with it. `LayoutTree`'s fragment pass measures a
box's rectangle from its own place plus its own offset, subtracting its
descendants' offsets back out, so a moved inner span does not grow its outer
one. The phase is
[`docs/phases/1175-relative-float-and-inline-insets.md`](../phases/1175-relative-float-and-inline-insets.md).

**Measured:** beside `main`'s binary of `ad47f922`, both built here, on a
400×80 host with `font: 16px/20px monospace`: the float row and the inline row
of the task's table go from `0, 0` to `300, 40`, the block row stays at
`300, 40`, the word beside the float stays at 40 and the word after the inline
box stays where the line put it. In paint, a float's rectangle moves from
`[0, 0]` to `[240, 30]` and a span's from `[0, 80]` to `[240, 110]` with their
glyphs, while the two words beside them stay at `(60, 0)` and `(19.27, 80)`.
`make -j2 test` passes all 1057 engine suites and the 114 checks of the
cross-origin suite; the phase has the tables and the gates.
