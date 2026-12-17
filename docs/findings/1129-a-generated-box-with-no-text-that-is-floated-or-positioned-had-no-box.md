# Finding 1129 — a generated box with no text that is floated or positioned had no box

**Status: fixed.** An out-of-flow or floated `::before` or `::after` is
blockified as an element is, so it is generated with no text in it, and with
text in it is a block box of its own. What is left is `main`'s own and stands
in two rows of `AGENTS.md`: an out-of-flow box with no offsets inside a line
is at its containing block's origin, and a float inside an inline box is not
laid out.

**Severity:** every generated box with `content: ""` and `position: absolute`,
`position: fixed` or `float` painted nothing at all on `main` (`406260c6`),
whatever its size, background or border, unless its `display` was `block`; a
generated box with text in it was a run of its host's line, which a float or
a positioned box is not. On the landing session's page `gen`, 20 of its 100
cells are such boxes: 19 are mended or nearer the browser here and none is
farther.

**Found by:** the landing session, on 13 December 2026, on the page `gen` of
generated boxes it tried against Phase 1106's first head (pull request 1106,
comment 7676098453), whose layout tree was `main`'s: rows 3 and 6, an
`::after` that is absolutely positioned and a `::before` that floats, each in
ten kinds of background. It filed the row whose file is
`docs/tasks/1106-a-generated-box-with-no-text-that-is-positioned-or-floated-has-no-box.md`.

**What changed:** `resolve_pseudo_element` in `src/css/StyleResolver.cpp`
blockifies an out-of-flow or floated box whose `display` is `inline` or
`inline-block` once the pseudo-element's cascade is over, as `resolve_style`
does for an element (CSS 2.1 §9.7 and §9.5.1, CSS Display 3 §2.7).
`generated_box` in `src/layout/LayoutTree.cpp` is untouched: the style it is
given is a block's, so it takes its block branch, which generates a box for
an empty `content`. `getComputedStyle(el, '::before').display` already
answered `block` for such a box; the style the layout generated it from said
`inline`. The phase is
[`docs/phases/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.md`](../phases/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.md).

**Measured:** on 37 pages at 800×600 against Chromium 158.0.0, each with one
host and one generated box, the head's picture is the browser's pixel for
pixel on every page; `main` differs on 24 of them, 960 pixels on 21, where a
40×24 box is missing. On the landing session's four pages of cells, measured
as it measures them, nothing is lost and nothing is farther from the browser
than on `main`. §3 of the phase has the numbers and the gates.
