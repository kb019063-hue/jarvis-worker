# Finding 1196 — a float inside an inline box was not laid out

**Status: fixed.** A float that is a child of an inline box is laid out and
painted: it is placed at the top of the line it comes on and moved down
while it does not fit beside that line or beside the floats already there
(CSS 2.1 §9.5.1), the lines are broken again around it, a box that comes
after it and does not fit beside it starts under it, and a generated box
that floats in a `span` host is laid out the same way. What is left is in
boxes too narrow for their words and stands in the task's file: a
shrink-to-fit box whose words stand in separate inline elements is too
wide, which is `main`'s own and the same without a float; a float that is a
direct child of a shrink-to-fit box is counted in its width; and four hosts
where Chromium stands the float elsewhere.

**Severity:** every float that is a child of an inline box had no box: its
rectangle was 0px by 0px, the words on its line stood where they stand
without it, and a floated `::before` or `::after` of a `span` was dropped
the same way. On the landing session's page of 10 December 2026 that is what
"floated generated boxes are not laid out" was. On this phase's four probes
108 lines are mended and none is lost.

**Found by:** the landing session, on 10 December 2026, on its page of
floated generated boxes in a `span` host. It filed the row whose file is
`docs/tasks/990-a-float-inside-an-inline-box-is-not-laid-out.md`.

**What changed:** `collect_items` in `src/layout/LayoutBox.cpp` marks a
floated box inside an inline box as an item of its own, and
`layout_inline_formatting_context` runs its line breaking twice: once to
find the line each such float comes on, then, with the float placed and its
band made, once more around the bands. `max_content_width` and
`min_content_width` in `src/layout/FloatTableLayout.cpp` count the float as
Chromium 158 does, and `emit_contents` in `src/render/PaintCommand.cpp`
paints the floats its inline boxes hold, which no walk reached before. The
phase is
[`docs/phases/1196-a-float-inside-an-inline-box-is-not-laid-out.md`](../phases/1196-a-float-inside-an-inline-box-is-not-laid-out.md).

**Measured:** against Chromium 158.0.8127.0 on 18 December 2026, beside
`main`'s binary of `e310ba64`. The row's page, an `inline-block` around
`one`, a 20×10 float and `two`, is 77.8px by 20px (77.81px in Chromium) with
the float at its top left and the words at 20 and 48.9, where `main` has
57.8 by 20, no float and the words at 0 and 28.9. The probes `fi` (64 lines) go from 48
wrong to 22, `fi2` (64) from 47 to 14, `fi3` (52) from 41 to 20 and `fi4`
(68) from 52 to 24; every line left in `fi` and `fi2` differs by a
hundredth of a pixel. The suite holds 42 hosts to the browser, in words
(`20+one`) so that it holds on a host whose monospace face is not this
sandbox's. The phase has the tables and the gates.
