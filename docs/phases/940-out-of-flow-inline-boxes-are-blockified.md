# An out-of-flow (or floated) `display: inline` box is blockified

**Phase 940, finding 940.** CSS 2.1 §9.7 (position) and §9.5.1 (float),
CSS Display 3 §2.7: an out-of-flow or floated box is **blockified** —
`display: inline` computes to `block`, `inline-block` to `block`,
`inline-table` to `table`. The engine never applied the rule anywhere.
`ComputedStyle::is_block_level()` reads `display` alone, so
`<span style="position:absolute">` kept `BoxType::InlineNode` in
`LayoutTree::build_boxes`; when the span held a block child,
`split_inline_box_around_blocks` split it apart and `--dump-layout` had no
box for the span at all, while a floated span stayed an `InlineNode` whose
`layout_float` comment had to note the exception. The read path answered
`getComputedStyle(…).display` from the declarations, so it said `inline`
where Chromium 158 says `block`.

## The measurements

The row's page (300px `position: relative` parent, `margin: 0`), run
through `tools/watch/chrome.sh` — Chromium 158, the package
`make reference-diff` uses — against `build/litebird --run-script`, both
on 8 December 2026:

| element | Chromium 158 | Litebird before | Litebird after |
| :--- | :--- | :--- | :--- |
| `#s1` `position:absolute` + block child, padding 5, border 3 | `display=block` rect `0,0,96,26` (content `8,8,80,10`) | `display=inline` rect `0,0,80,10` (the split-out inner block, no edges of its own) | `display=block` rect `0,0,96,26` |
| `#s2` same with `display:inline-block` | `display=block` rect `0,60,96,26` | `display=inline-block` rect `0,60,96,26` | `display=block` rect `0,60,96,26` |
| `#s3` absolute, inline content only | `display=block` rect `0,110,*,20` | `display=inline` rect `0,0,0,0` (no box) | `display=block` rect `0,110,*,20` |
| `#f1` `float:left` span | `display=block` rect `0,140,*,36` | `display=inline` rect `0,0,0,0` (no box) | `display=block` rect `0,140,*,36` |
| `#c1` static control | `display=inline` | `display=inline` | `display=inline` |

(`*` is font-measured: the engine's `floated` measures 78px where
Chromium's is 72, which is glyph advance, not box model.)

## What changed

**1. The cascade blockifies after it settles**
(`src/css/StyleResolver.cpp`, end of `resolve_style`). Once the whole
declaration loop has run — `display` and `position` may come in any
order, so the rule cannot live in either `apply_longhand` — an
out-of-flow or floated box whose `display` is `Inline` or `InlineBlock`
gets `Display::Block`. The engine's enum has no `inline-flex` or
`inline-grid` (both parse to the block-level keyword), so those already
had a block box; only the two inline forms changed. `build_boxes` then
reaches `create_block` for the span, `split_inline_box_around_blocks` is
no longer asked to take it apart, and the DOM geometry sync (which skips
`InlineNode`) attributes the border box to the element: the row's
`missing #s1` becomes `(8,8,80,10)`.

**2. The read path blockifies the same way**
(`src/js/DomStyleBindings.cpp`, `computed_longhand` for `display`).
`getComputedStyle` answers from the declarations, so the same rule is
applied to the serialised answer when the computed `position` is
`absolute`/`fixed` or the computed `float` is not `none`: `inline` and
`inline-block` read `block`, `inline-flex` reads `flex`, `inline-grid`
reads `grid`, `inline-table` reads `table`.

**3. An out-of-flow box neither joins nor splits an inline run**
(`src/layout/LayoutTree.cpp`, `normalize_block_children`). With the span
blockified, counting it as a block child of its paragraph wrapped each
side of it into its own anonymous block and broke the line in two —
Chromium keeps `abcd <span position:absolute>X</span> efgh` on one line
(`efgh` at `y=0 x=44` in both engines). `establishes_ifc` already skipped
out-of-flow children the same way; the normalizer now does too, in both
of its passes. This is also the row 873 ("an absolutely positioned box
among text") page's second example: `text <div position:absolute>Z</div>
 more` is one line again, where it used to be two anonymous blocks.

**4. An inline formatting context still paints its out-of-flow children**
(`src/render/PaintCommand.cpp`). A box with line boxes painted its
in-flow children into those lines and skipped `paint_phases` entirely —
which also skipped the top layer's `take` and steps 2/8/9, so a modal
`<dialog>` that was a direct child of a box with lines was never painted
(suite 517 caught it the moment the body's own lines appeared). The
stacking-context collect now scans an IFC box's direct children for
out-of-flow boxes (its in-flow subtree still stays in the lines), and
`paint_atom` runs steps 2/8/9 when the box has lines.

## Verification

- `tests/suites/940-out-of-flow-inline-boxes-are-blockified.cpp`: the
  five rows of the table above through `TestPage` (computed + rects) and
  through `HtmlParser`/`LayoutTree::build` (box types and content boxes:
  `s1` content `(8,8,80,10)`, `f1` a `BlockNode` at `0,140` 36 high, `c1`
  still an `InlineNode`). With both halves of the fix mutated out it
  fails at its first computed assertion; restored, it passes.
- `make -j2 test` → 895 suites; conformance 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188; `make reference-diff` → 32 pages, 274
  boxes, all agree with Chromium; `check_suites` and `check_docs` clean.
- Row 873's two pages re-run as the task file asked: the inline span is
  painted at `(100,120)` with `getBoundingClientRect` `100,120,11,20`
  (it used to be painted nowhere and read `0,0,0,0`), and both pages keep
  their text on one line. The static position of an out-of-flow box
  inside a line (Phase 774's remainder) is still row 873's and untouched.

## Files

- `src/css/StyleResolver.cpp` (cascade post-pass).
- `src/js/DomStyleBindings.cpp` (computed `display`).
- `src/layout/LayoutTree.cpp` (`normalize_block_children`).
- `src/render/PaintCommand.cpp` (IFC box's out-of-flow steps).
- `tests/suites/940-out-of-flow-inline-boxes-are-blockified.cpp`,
  `tests/test_suite.cpp` (`floats_of_no_height_cost_nothing_and_still_count`
  read its floated spans' text from `para->line_boxes`, the structure
  inline floats left behind; the spans blockify now, so the text is read
  from the paragraph's anonymous block — the place the same suite already
  reads a floated `div`'s text in `float_shrinks_inline_line_boxes`).

## Still open

- `display: inline-table` never parses (the one-keyword fall-through
  leaves the parent's display), so §9.7's `inline-table → table` has
  nothing to translate; that is a parse gap of its own.
- Row 873's static position half (an out-of-flow box with no offsets
  takes the corner of its containing block instead of its line's
  position) is unchanged.
