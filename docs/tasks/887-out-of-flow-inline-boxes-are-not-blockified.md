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

**Done in Phase 940** ([phase](../phases/940-out-of-flow-inline-boxes-are-blockified.md),
[finding](../findings/940-the-cascade-never-blockified-an-out-of-flow-box.md)):
the whole row. `resolve_style` blockifies after the cascade (out-of-flow or
floated, `inline`/`inline-block` → `block`), `computed_longhand` answers
`getComputedStyle` with the same table (Chromium's `block` for `#s1`, `#s2`, a
floated span), `normalize_block_children` keeps an out-of-flow box from
splitting the paragraph's line, and the paint walk takes an IFC box's
out-of-flow children in steps 2/8/9. A floated span gets the same treatment
(`§9.5.1`): it becomes a `BlockNode` with a box, where it used to have none.
The DOM geometry sync needs no rule of its own — it skips `InlineNode`, and
the span is not one any more. `tests/suites/940-out-of-flow-inline-boxes-are-blockified.cpp`
holds the five measured rows (both halves mutated out → signal at the first
computed assertion); `make reference-diff` grades 32 pages, 274 boxes, all
agreeing with Chromium.

**Still open:** `display: inline-table` never parses — the one-keyword
fall-through leaves the parent's display — so §9.7's `inline-table → table`
has nothing to translate; that is a parse gap of its own. Row
`873-an-absolutely-positioned-box-among-text.md`'s two pages both behave now
(the inline span paints at `(100,120)` and reads `100,120,11,20`, both pages
keep their text on one line), but that row's static-position half — an
out-of-flow box with no offsets taking the corner of its containing block
instead of its line's position — is untouched and stays with it.

## Files

- `src/css/StyleResolver.cpp` (§9.7 / §9.5.1 blockification post-pass at the
  end of `resolve_style`).
- `src/js/DomStyleBindings.cpp` (the same table on the computed-`display`
  read path).
- `src/layout/LayoutTree.cpp` (`normalize_block_children`: out-of-flow boxes
  neither join nor split an inline run).
- `src/render/PaintCommand.cpp` (steps 2/8/9 and the top layer's `take` for
  an IFC box's out-of-flow children).

## Described in

- CSS 2.1 §9.7 ("Relationships between `display`, `position`, and `float`"),
  §9.5.1 (floats blockify), CSS Display 3 §2.7.
- `docs/phases/887-abspos-auto-width-shrinks-to-fit.md`, which found and
  scoped out this defect.

## Note

The suite's Chromium numbers come from `tools/watch/chrome.sh` (Chromium 158,
the package `make reference-diff` uses), 8 December 2026: `s1` `0,0,96,26`,
`s2` `0,60,96,26`, `s3` `0,110,*,20`, `f1` `0,140,*,36`, `c1` `display=inline`
(`*` font-measured). Re-run them with the same script if the page changes.
