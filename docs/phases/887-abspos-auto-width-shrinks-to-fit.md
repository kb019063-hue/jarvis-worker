# An absolutely positioned box with `width: auto` shrinks to fit

**Phase 887, finding 887.** CSS 2.1 §10.3.7 sizes an absolutely positioned,
non-replaced box whose `width` is `auto`:

- when `left` and `right` are both stated, the width is whatever is left of the
  containing block once insets, margins, borders and padding are paid;
- when either inset is `auto`, the width is **shrink-to-fit**:
  `min(max(preferred minimum width, available width), preferred width)`, where
  `available width` is the containing-block width minus stated insets, margins,
  borders and padding.

Before this phase, `LayoutBox::resolve_out_of_flow_positions` called
`box->layout(cb.width, cb.height)` unconditionally. A block laid out with
`cb.width` as its available width and `width: auto` took the whole containing
block; the code overwrote `d.content.width` with the right number *after*
`layout()` only when both insets were stated, and shrank it to `line_boxes`
widths only when an IFC had lines. Blocks, flex rows and empty boxes kept
`cb.width` (or `cb.width - left`), and even the `left`+`right` branch laid out
percentage children against `cb.width` before shrinking the parent around them.
Lander measured a 784px tooltip around the 48px word `short`, and a 50% child
inside `left:20px; right:30px` got `142px` (half of `284`) instead of `117px`
(half of `234`).

## What changed

**1. Percentages and edges resolve before the width is solved**
(`src/layout/LayoutBox.cpp`, `resolve_out_of_flow_positions`).

`box->width_basis_override` is set to `cb.width` for the duration of the pass,
then `box->resolve_percentages(cb.width, cb.height)` and `apply_style_edges()`
run first. That resolves percentage `min-width`/`max-width`/`width`, percentage
`padding` and `border`, and auto margins against the containing block rather
than the shrink-to-fit answer (`#b4`: `padding: 5%` of 300px is 15px a side even
around an 80px child; `#b6`: `min-width: 50%` is 150px). It also stops a stale
`dimensions.content.width` from a previous layout pass feeding `apply_style_edges`.

**2. The width is solved *before* `layout()`, not after it.**

- `h_edges = border + padding`, `inset = stated left + stated right`.
- If `width` is not `auto`, the content width is the style width (already
  resolved against `cb.width`), clamped by `min_width`/`max_width`, and a
  `width` auto-margin absorbs any leftover only when **both** insets are stated.
- If `width` is `auto`, auto horizontal margins become `0` (§10.3.7 rule 3).
  When both insets are stated, `content = max(0, cb.width - inset - ml - mr - h_edges)`.
  Otherwise `available = max(0, cb.width - inset - ml - mr - h_edges)` and the
  content width is `constrained(clamp(min_content, available, max_content))`.
  Either way `layout_width = content + ml + mr + h_edges`, because
  `layout_block` subtracts margins from its available-width parameter before
  calling `width_or_available`.
- Vertical `top`+`bottom` with `height: auto` is likewise solved into
  `height_or_auto` before `layout()`, so children see the stretched height too.
- `box->layout(layout_width, cb.height)` then runs with the solved width. After
  it returns, the solved `content.height` (for stretched boxes) is restored,
  `width_basis_override` is restored, and the remaining definite-width
  auto-margin cases (single auto absorbs `leftover`, both auto split `leftover/2`
  when positive, else `margin-right = leftover`) are applied before `x` is
  solved from `left`, `right`, or the Phase 774 static position.
- In `layout_block`, in-flow §10.3.3 auto-margin expansion
  (`margin-left = margin-right = 0` then absorb `avail - outer`) is now gated on
  `!s.is_out_of_flow()` (as well as `!s.is_inline_block()`), so it never fights
  §10.3.7 during `width_or_available`.

**3. Intrinsic measurement of the things an abspos box wraps**
(`src/layout/FloatTableLayout.cpp`).

Probes against Chromium 158 exposed three intrinsic-width defects that only
showed once abspos boxes actually asked `min_content_width()`:

1. **Out-of-flow children** were counted in their parent's min-content width: an
   abspos `#a13` containing only an abspos `#b13` (55px child) measured 55px
   instead of `0`. `min_content_width` now skips `child->style->is_out_of_flow()`.
2. **Adjacent atomic inline-blocks** were *summed* (`+=`) in `min_content_width`:
   two 120px inline-blocks gave min-content 240 instead of 120, defeating wrap
   at the 184px available width. Atomic inline-blocks and images now raise the
   running `max` floor (and fixed-width inline-blocks no longer add `style`
   margins on top of `max_content_width`, which already includes `d.margin`).
3. **Horizontal flex rows** fell through to the generic `max` over children
   (50px for two 50px `flex:none` items; 120px for two 120px items). Both
   `min_content_width` and `max_content_width` now recognise
   `BoxType::FlexNode` rows: nowrap min-content is the sum of item outer
   min-contents (fixed-basis/width items use `max_content_width`, which already
   carries margins; auto items add `style` margins) plus `column-gap * (n-1)`;
   `flex-wrap` min-content is the largest item plus gaps; max-content is the sum
   of item outer max-contents plus gaps.

## Verification

- **Reference corpus:** new page `tests/reference/corpus/abspos-auto-width.html`
  (54 graded boxes: static/left/right/stretch, 50% child inside solved width,
  min-content overflow, wrapping inline-blocks, min/max/border-box clamps,
  percentage min-width/padding/width, empty & nested abspos, stated and auto
  margins, flex nowrap/wrap, and font-free IFC
  wrap/floor cases). On `main` (`112d2156`) **25 of 54 boxes disagree** with
  Chromium 158, worst deviation **284.000px**.
  With this phase: **0 of 54 disagree, `max_dev = 0.0`**, no tolerance entry.
- **Whole corpus:** `make reference-diff` — 32 pages, 274 boxes, 0 disagree.
  `make reference-diff-write` records the new page at 0 debt without touching
  any existing entry. Live text was tried first on `#a25`/`#a26` and CI's runner
  disagreed on those two alone (`44.313px` of glyph advances; all 52 fixed-px
  boxes agreed at `0.000px`), per `tests/reference/README.md` ("No text, where
  the point is not text"): the page now asks IFC wrap/floor with inline-blocks,
  and text shrink-to-fit is pinned host-font-independently in suite 887.
- **WPT pixel reftests:** `make reftests-write` — **0 new** disagreements and
  **3 debts paid** (333 → **336 of 502** pairs agree):
  `css-backgrounds/css3-background-clip-{border,content,padding}-box.html`.
  Their `#div3` states all four insets (`0`) with `15px` border + `15px`
  padding and `background-clip: content-box`; solving both width and height
  *before* `layout()` (with `apply_style_edges()` already run) gives
  `dimensions.content` the true `140×140` box at `(30, 30)` that the painter
  clips to. All three lines are deleted from `tests/wpt-reftests/ledger.txt`.
- **Unit suites:** `make test` — all 858 suites passed after merging #875
  (plus 114/114 cross-origin checks). New
  `tests/suites/887-abspos-auto-width-shrinks-to-fit.cpp` pins 21 boxes by
  Chromium pixel values, checks that single-line text content width equals
  its line width (`204.688px`), and re-runs `resolve_out_of_flow_positions`
  over a dirty tree to prove intrinsic measurement is idempotent once
  margins are populated. Also passed under
  `make -j2 asan-suite SUITE=tests/suites/887-abspos-auto-width-shrinks-to-fit.cpp`
  with no ASan/UBSan findings.

## Scoped out

- **§9.7 blockification of out-of-flow inline boxes:** `<span style="position:absolute">`
  around a `<div>` still keeps `BoxType::InlineNode` and loses its box in
  `split_inline_box_around_blocks`. Filed as
  `docs/tasks/887-out-of-flow-inline-boxes-are-not-blockified.md` (touches
  `StyleResolver.cpp` / `LayoutTree.cpp`, outside this sizing rule).
- **IFC strut height at `font-size: 0; line-height: 0`:** wrapped inline-block
  lines carry a ~15.54px strut height where Chromium gives 0. Unrelated to
  §10.3.7 horizontal sizing; the corpus page pins heights with block/flex
  children so width and height both grade at 0.000px.
