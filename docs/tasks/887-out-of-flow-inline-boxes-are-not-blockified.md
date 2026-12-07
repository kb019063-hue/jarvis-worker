# An out-of-flow `display: inline` element is not blockified and loses its box around blocks

CSS 2.1 §9.7 (and CSS Display 3 §2.7 / §3.1 blockification): when `position` is
`absolute` or `fixed`, `display: inline` computes to `block` (and `inline-table`
to `table`). In this engine `ComputedStyle::is_block_level()` looks at `display`
alone, so `<span style="position:absolute">` keeps `BoxType::InlineNode` in
`LayoutTree::build_boxes`. When the span holds a block child,
`split_inline_box_around_blocks` splits the inline box around the child and the
named span ends up with no box of its own in `--dump-layout`, while its child
sits in flow at the corner.

Measured on 7 December 2026 against Chromium 158 (`make reference-diff`, 300px
`position: relative` parent at `margin: 0`):

```html
<div class="rel"><span id="s1" style="position:absolute;padding:5px;border:3px solid #000"><div style="width:80px;height:10px"></div></span></div>
```

- Chromium 158: `#s1` is `display: block`, content box `(x=8, y=8, w=80, h=10)`.
- Litebird (`main` `112d2156` + Phase 887): `missing #s1: the reference lays it
  out as a span and the dump has no box for it`; the inner 80×10 block is dumped
  at `(0, 0)` with no `#s1` box around it, so padding, border, background and
  the §10.3.7 width/position of `#s1` never apply.
- Control: adding `display: inline-block` (`#s2`) already goes through
  `LayoutBox::create_block` and agrees with Chromium `(8, 8, 80, 10)`.

**Still open:** blockification of out-of-flow inline boxes (and checking that
floats, whose `layout_float` comment also notes "a floated inline keeps
`BoxType::InlineNode`", get the same §9.7 treatment where it is missing), plus
how `split_inline_box_around_blocks` and `LayoutTree`'s DOM geometry sync should
attribute an abspos inline's box once it is blockified. `StyleResolver.cpp` and
`LayoutTree.cpp` were deliberately not changed in Phase 887 because §9.7
blockification affects every out-of-flow inline, not only `width: auto` sizing.

## Files

- `src/css/StyleResolver.cpp` / `include/litebird/css/StyleResolver.hpp` (§9.7 computed `display` blockification on `is_out_of_flow()` / `is_floated()`).
- `src/layout/LayoutTree.cpp` (`build_boxes` box-type choice, `split_inline_box_around_blocks`).

## Described in

- CSS 2.1 §9.7 ("Relationships between `display`, `position`, and `float`").
- `docs/phases/887-abspos-auto-width-shrinks-to-fit.md`, which found and scoped out this defect.

## Note

Check WPT `css-display` / `css-position` and `--dump-layout` after the change:
`diff_reference.py` reports an element with no dumped box as `missing`, so a
span that gains a proper block box moves from `missing` to graded.

Related but distinct: `873-an-absolutely-positioned-box-among-text.md` covers
a text-only abspos `span` *beside text* (which does get an `InlineBox` in
`--dump-layout`, then is dropped by paint and `getBoundingClientRect`, and
lacks an IFC static position). Once §9.7 blockifies out-of-flow spans into
block boxes, that first case's box type changes too — check whether that row
is claimed before touching `StyleResolver`/`LayoutTree`, and re-run its two
examples as part of verifying this one.
