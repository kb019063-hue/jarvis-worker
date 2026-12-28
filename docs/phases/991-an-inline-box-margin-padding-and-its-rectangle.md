# Phase 991 — an inline box takes a negative and a percentage margin, and its rectangle is the border box

The row (`docs/tasks/898-an-inline-box-takes-no-negative-and-no-percentage-margin.md`,
row 130) measured eight lines in a 400px block: a negative margin does nothing, a
percentage margin or padding is dropped, and a padded inline box is painted with its
padding and measured without it. This closes those lines, and the two the table has
left (`padding-left: 5%` reads and paints, and a rectangle read after two letters)
with them.

## The rule

CSS 2.1 §8.3 and §8.4 make a horizontal margin and every padding on an inline box a
flat length or a share of the **containing block's width**; §10.3.1 leaves the width
itself to the content. A negative margin is a margin, so it pulls the pen back.
CSSOM View §6 makes `getBoundingClientRect` the union of **border boxes**, and an
inline element's border box is its glyphs plus the padding and border either side.

| on the `<span>`, 400px block | before | after |
| :--- | :--- | :--- |
| `margin-left: -20px`, first on its line | 0 | -20 |
| `margin-left: 5%` | 0 | 20 |
| `margin-left: -8px` after two letters | right after the letters | 8 back |
| `margin-left: 5%` after two letters | right after the letters | 20 further |
| `padding-left: 20px`, `getBoundingClientRect().width` | 9.6328125 (the letter) | 29.6328125 |
| `padding-left: 5%`, read and painted | nothing | 20 |
| `padding-left: 20px; background`, width | 29.6328125 (the spacer) | 29.6328125, once |

## What the work is

Three things, in two files.

1. **`resolve_percentages` reaches an inline box.** A block child is laid out through
   `LayoutBox::layout`, which clears its percentages; an inline box is read by
   `collect_items` from the formatting context above it, and no `layout()` ever ran on
   it. `layout_inline_formatting_context` now walks the inline descendants it is about
   to collect — not an inline-block, which lays itself out — and resolves each one
   against the formatting context's content width, which is the same basis a block
   child gets. A `calc()` keeps working: `resolve_percentages` adds the share to the
   length part the cascade stored, rather than replacing it.
2. **A negative margin is a spacer that pulls the pen back.** `collect_items` pushes a
   margin as an `InlineItem` of its width; it refused anything `<= 0`, so a negative
   margin was dropped silently. It now refuses only zero, and refuses a negative width
   for the spacers that *paint* a box, since a padding and a border are non-negative
   and only the margin may be negative. The pen still starts
   `0` — `frag.rect.x = current_x` — so an inline box first on its line starts at
   `-20` when its margin says so, which is what the standard's arithmetic gives and
   what Chromium draws.
3. **The rectangle starts at the border box.** The fragment a line box holds is the
   inline box's **content**; `LayoutTree` unions those into the element's
   `getBoundingClientRect`. `collect_items` pushes a padding-and-border spacer either
   side of the contents, but only when the box paints a background or a border — a
   bare padding is kept out of the geometry on purpose — so the union is short by the
   edges exactly when nothing painted them. `LayoutTree` now grows each fragment by
   the box's own padding and border when no spacer was painted, mirroring the
   condition the spacer itself is pushed under, so a painted padding is counted once
   and an unpainted one is counted at all.

## What it found on the way

`getBoundingClientRect()` of an inline box after two letters is the **fragment's**
rectangle, not the line's. Before this phase the union of the fragments was
`19.265625` wide where the box is `9.6328125` of glyphs: the conditional value on
`text-indent`. Its own margins and its line offset are the same story, and a test that
measures an inline box's rectangle after anything else on its line measures the wrong
thing.

## Where it is checked

`make suite SUITE=tests/suites/991-an-inline-box-margin-padding-and-rectangle.cpp`,
13 cases in a 400px block with `font: 16px/20px monospace`, every expectation written
as arithmetic on the letter's own measured advance rather than typed in from the task
file. On the tree of `main` before this phase it fails nine of the thirteen, with the
numbers the task file records:

```
a negative margin, first on its line: 0.000000 != -20.000000
a percentage margin, first on its line: 0.000000 != 20.000000
a padded box's width is the letter and its padding: 9.632812 != 29.632812
```

The controls that must not move are the positive margin and the painted padding; the
suite failed a first draft that counted a painted spacer twice, which is why the
rectangle is grown by the edges only under the condition the spacer is pushed under.

## The whole suite

`make -j2 test` **929 suites**, all passing. `make render-conformance` **77/78 pages**
with one recorded (`bidi_rtl_reorders_inline_atomic_boxes`), `make wpt`
**9,570/9,824** subtests with the same 254 listed, `make conformance` **1,973/1,973**,
`make js-conformance` **1,154/1,158**, `make dom-conformance` **678/678**,
`make reference-diff` **34 pages, 293 boxes, 0 disagree**. `make fuzz` needs the
sanitizer build, which is CI's.

## Still open

The task's seventh row — a padded inline box with **no** background or background
painted **later** on the line — is right for the padding this phase measured, but
the split-inline pass (`split_inline_box_around_blocks`) and a box broken across two
lines each add their own rect to the union, which is the next row of its own. Vertical
margins on an inline box still do not move it (§8.3 leaves them no effect), and a
percentage **height** on an inline box has no containing block to be a share of.
