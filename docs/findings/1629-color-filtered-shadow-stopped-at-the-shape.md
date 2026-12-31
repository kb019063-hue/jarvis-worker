# Finding 1629: Color-filtered shadows stopped at the shape

Phase 1583 applied destination-reading compositing across the clip for a single
opacity filter, but other filters still left the background outside the shape.
With `brightness(0%)`, a green canvas shadow and `source-in`, Chromium 158
clears the clip and then composes the source with the shadow; the engine kept
uncovered destination pixels.

[Phase 1629](../phases/1629-color-filtered-shadows-cover-the-clip.md) handles
single pointwise color filters while preserving their source alpha for the
shadow. A 1,001-reading trial mends 351 differences with zero LOST; spatial
filters, chains and precision remain in the
[task](../tasks/1380-a-destination-reading-operation-stops-at-its-shape.md).
