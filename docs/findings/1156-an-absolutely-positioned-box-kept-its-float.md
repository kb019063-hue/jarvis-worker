# Finding 1156 — an absolutely positioned box kept its float

**Status: fixed.** A box with `position: absolute` or `position: fixed` has
the computed `float` of `none`, for an element and for a generated box; the
layout does not float it, and the box holds the floats inside it. What is
left is `main`'s own and stands in four rows of `AGENTS.md`: the static
position of an out-of-flow box with no offsets, the rectangle of an inline
element that is a flex or grid item, a `position: relative` floated or inline
box that `left` and `top` do not move, and a float, a box with `overflow`
other than `visible` or an inline-block that grows to its lowest float
although it has a height of its own.

**Severity:** every absolutely positioned box that declared a float was laid
out as a float as well, so the text beside it moved over, and
`getComputedStyle(el).float` answered the declared value. On the landing
session's page `gp` 80 lines are mended and none is lost; on this phase's
page `pr` 59 are mended and none is lost.

**Found by:** the landing session, on 16 December 2026, on the page that
tried #1129 (a generated box with no text that is floated or positioned has
a box; Whimbrel), where a `::before` with `content: ""`, `position: absolute`
and `float: left` moved the word beside it. It filed the row whose file is
`docs/tasks/1151-an-absolutely-positioned-box-keeps-its-float.md`.

**What changed:** CSS 2.1 §9.7 gives a box with `position: absolute` or
`fixed` the computed `float` of `none`. `resolve_style` and
`resolve_pseudo_element` in `src/css/StyleResolver.cpp` now set
`float_type = FloatType::None` on an out-of-flow box once its cascade is
over; `computed_longhand` in `src/js/DomStyleBindings.cpp` answers `none` for
`float` when the computed `position` is `absolute` or `fixed`;
`establishes_bfc` in `src/layout/FloatTableLayout.cpp` is true for an
out-of-flow box whatever its computed float (CSS 2.1 §9.4.1); and the inline
formatting context in `src/layout/LayoutBox.cpp` makes no float band of a box
that is not floated, so the text beside it stays where it is. An out-of-flow
box with a height of its own keeps that height. The phase is
[`docs/phases/1156-an-absolutely-positioned-box-has-no-float.md`](../phases/1156-an-absolutely-positioned-box-has-no-float.md).

**Measured:** against Chromium 158.0.0 on 16 December 2026, beside `main`'s
binary of `97d3ec4`. The landing session's page `ec` (5 lines) goes from 5
wrong to 0, `gb` (6,913 lines) from 1,190 to 1,190, `gp` (15,361 lines) from
6,280 to 6,200, and this phase's `pr` (119 lines) from 71 to 12: 149 lines
mended, none lost. The 12 that are left are `main`'s own, ten of them named
in rows of `AGENTS.md` and two a hundredth of a pixel in a text width. The
phase has the tables and the gates.
