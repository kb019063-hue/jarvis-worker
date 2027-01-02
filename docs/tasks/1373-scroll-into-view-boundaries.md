# scrollIntoView: transformed geometry and asynchronous boundaries

[Phase 1373](../phases/1373-scroll-into-view.md) implements immediate alignment
through ancestor scrollports, replacing a no-op. The independent fixture
`tests/computed/1373-scroll-into-view.{html,js}` keeps its limits measurable:
The main fixture has 570 questions, 412 mended, zero lost, 22 still different
from Chromium 158. A separate two-question control exposes one lost answer
through the already-broken transformed bounding rectangle. Junco relayed the
person's ruling in #1373: this is an existing fault by another door and may
land with a lander-written row; this phase need not repair transformed geometry.

## Still open

- **Transformed targets: 22 differences.** The `translated:*` questions add
  `transform:translate(10px,20px)` to a target. Its layout bounding box omits
  that transform, so default scrolling ends at `90/150`, not Chromium's
  `100/170`. These are not new losses: main never scrolls it (`0/0`). Scaling,
  rotation, ancestor transforms and SVG drawn bounds need a proper transformed
  geometry path, not a translation-only patch that changes the public getter
  in passing.
  `1373-scroll-into-view-transform-control.{html,js}` proves why that matters:
  top20 + translateY(-20) reads20 in the old getter (main/fixed), not Chromium0;
  the new operation then scrolls20 instead of zero. Its `LOST1` is an existing
  geometry fault exposed by a newly working operation, explicitly classified
  to land with a lander-written row, not a claim of no regression.
- **Smooth animation and interruption — Phase 1774 bounded slice.**
  [Phase 1774](../phases/1774-scroll-into-view-interruption.md) and
  [finding 1774](../findings/1774-one-interrupted-ancestor-cancelled-the-whole-scrollintoview.md)
  add per-scrollport supersession and cancellation, `{interrupted:true}`
  results, aggregate ancestor completion, and `scrollend`. Viewport events
  bubble from `document` through `window` with `document` as the target.
  Smooth movement remains one queued jump: interpolated frames and a shared
  animation clock are still open. Existing `scrollTo`/`scrollBy` retain their
  earlier synchronous-smooth and return-value limitations, general same-task
  scroll-event coalescing remains outside this slice, and coordinated
  visual-viewport behavior and viewport-specific Promise/event timing remain
  separate.
- **Logical/negative ranges.** Alignment currently uses physical x/y for
  horizontal-tb, rightward scrolling. RTL's negative origin and vertical
  writing modes still need the scrolling-area/offset layer to represent their
  ranges. Do not hide these with a special no-op in scrollIntoView.
- **Scroll snap, cross-document frames, quirks-body propagation and flattened
  slot ancestry** are not completed by the inside-out element/viewport walk.
  Fixed boxes with transformed containing blocks are another geometry-model
  boundary to test explicitly.

These are open capabilities, not rows of an expectation ledger. Painting at
scroll offsets, clipping, sticky positioning and the long unbreakable word's
scrolling extent remain separate work from this operation.

## Files

`src/js/DomElementBindings.cpp`, `src/layout/LayoutTree.cpp`, the scrolling
area/offset representation, the independent fixture above, and the Phase 1774
focused suites.

## Reference

CSSOM View, Element.scrollIntoView and determine-the-scroll-into-view-position;
CSS Scroll Snap, scroll margin and scroll padding. The phase records the
Chromium version and replay command.
