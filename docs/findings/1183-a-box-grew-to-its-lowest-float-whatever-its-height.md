# Finding 1183 — a box grew to its lowest float whatever its height

**Status: fixed.** A box whose height is not `auto` is that high, and a float
inside it overflows: a float, a box with `overflow` other than `visible` and an
inline-block with `height: 10px` around a 40×30 float are 10px high, as
Chromium 158 has them. Only an `auto` height grows to the lowest float.

**Severity:** the commonest idiom of a style sheet — `overflow: hidden` to
contain a float, an inline-block of a set height — was that high only by
accident of the float inside it, and a box that asked for 10px and held a 30px
float was 30px. Four boxes of the row's table were wrong; nothing that
answered right on `main` moved.

**Found by:** Whimbrel, on 16 December 2026, while measuring Phase 1156 (an
absolutely positioned box keeps its float), which narrowed the same line for an
out-of-flow box only. It filed the row whose file is
`docs/tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md`.

**What changed:** CSS 2.1 §10.6.3, §10.6.5 and §10.6.6: a box whose height is
not `auto` is that high, and a block formatting context contains its floats
only so far as its height is auto. The grow-to-the-lowest-float line in
`LayoutBox::layout_block` (`src/layout/LayoutBox.cpp`) now asks `s.height <
0.0f` and not `!s.is_out_of_flow()`. `min-height` and `max-height` are applied
afterwards and win; `establishes_bfc` and `layout_table_cell` are unchanged. The
phase is
[`docs/phases/1183-a-box-with-a-height-of-its-own-keeps-it.md`](../phases/1183-a-box-with-a-height-of-its-own-keeps-it.md).

**Measured:** against Chromium 158.0.0 on 16 December 2026, beside `main`'s
binary of `311889e`. The row's six boxes go from four wrong (`30` for the
`height: 10px` float, the `overflow: hidden` box and the inline-block) to none;
the two that were right (the in-flow box with no block formatting context, and
`min-height: 10px`) are unmoved. A 16-box suite and three painted pages hold
it; `make -j2 test` is 1066 suites green. The phase has the tables and the
gates.
