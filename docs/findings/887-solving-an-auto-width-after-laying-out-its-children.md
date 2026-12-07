# A width solved after layout, and a tree that had never been asked its minimum

**Finding 887.** There were two bugs hiding under "an absolutely positioned box
with `width: auto` is as wide as its containing block". The obvious one was that
shrink-to-fit was missing. The deeper one was the order of operations: the code
that knew the width ran *after* the code that laid out the children.

```cpp
box->layout(cb.width, cb.height);   // children lay out against cb.width
if (bs.has_left && bs.has_right && width_is_auto) {
    d.content.width = ...;          // parent width overwritten afterwards
}
```

Overwriting `d.content.width` after `box->layout()` fixes a debug dump and fixes
nothing inside the box. Text has already chosen line breaks against `cb.width`;
a `width: 50%` child has already resolved against `cb.width` (`142px` inside a
`left:20px; right:30px` box whose true content width is `234px`, where half is
`117px`); a flex container has already chosen whether to wrap. Solving the width
after layout is like measuring a room after the furniture is built to fit the
hallway. And the `layout_width` parameter is not even the content width:
`layout_block` subtracts `d.margin.left + d.margin.right` from it, so passing a
content width when margins are non-zero shrinks the box a second time by its
own margins. What must be passed in is `content + margin_left + margin_right +
border + padding`, after percentages have been resolved against the containing
block via `width_basis_override`.

**The second surprise: nobody had asked blocks or flex rows for `min-content`.**
Floats had shrink-to-fit, so `min_content_width` existed — but only for inline
content (`max` over unbreakable words) and explicit `width`. Once an abspos box
asked `min_content_width()` on real subtrees, three wrong answers came back:

- An abspos box containing *only another abspos box* claimed a min-content width
  of `55px` (Chromium: `0`), because the generic walk did not skip
  `is_out_of_flow()` children.
- Two adjacent `width: 120px` inline-blocks claimed min-content `240px` because
  atomic inlines were `+=`'d together (Chromium: `120px`, since they can sit on
  separate lines). Worse, fixed-width inline-blocks added `style.margin` on top
  of `max_content_width()`, which already includes `d.margin` — harmless on a
  fresh tree, but a double-count on any re-layout once `d.margin` is populated.
- A horizontal flex row claimed min-content `max(children)` (`50px` for two
  `flex: none` 50px items; Chromium: `100px`), because `BoxType::FlexNode` fell
  through to the block `max` rule even though a nowrap row cannot stack its
  items vertically.

**The margin trap.** `layout_block` still ran the in-flow §10.3.3 rule
("if `width` is not auto and both margins are auto, set them to 0; solve any
remaining auto margin from `avail - outer`") on out-of-flow boxes during
`width_or_available`. Under §10.3.3 a definite-width block with `margin: auto`
centers itself inside whatever width it is handed; under §10.3.7 a definite-width
abspos box with `left:10px; margin-left:auto` and `right:auto` must set *both*
auto margins to `0` and sit at `x=10`, not absorb `cb.width - left - width`.
Passing a pre-solved width into `layout_block` without gating `!s.is_out_of_flow()`
would have silently shifted right-anchored and auto-margined abspos boxes.

**Measured.** The new corpus page `abspos-auto-width.html` (54 boxes) went from
25 disagreements (worst `284.000px`) to `0` (`max_dev = 0.0`), with no tolerance
asked. The whole corpus is 32 pages / 274 boxes / `0` disagree. Three WPT
reftest debts were paid at once (`css-backgrounds/css3-background-clip-{border,content,padding}-box.html`,
333 → 336 of 502 pairs agreeing, `0` new): all three clip a yellow background to
`content-box` on an abspos box with all four insets `0`, `15px` border and
`15px` padding — the painter read a content rect patched after `layout()`
until width and height were solved before it. A relayout-idempotency test —
dirty every box, run `resolve_out_of_flow_positions` again, compare all 21
content rects — passes, which is what proves margins are not counted twice on
a second pass. CI also caught two live-text boxes on the
first push of the corpus page: every fixed-pixel box agreed at `0.000px` on
GitHub's runner, while unstyled text differed by `44.313px` of font advances
between hosts — which is why the corpus rule says *no text where the point is
not text*, and why text shrink-to-fit belongs in a unit invariant
(`content.width == line.width`) rather than a cross-host pixel ledger.

**The rule it leaves.** *A box that computes its own width must compute it
before laying out its children, with percentages based on its containing block —
and asking `min-content` of a subtree is a test of that subtree's intrinsic
sizing rules, not a free oracle.*
