# Finding 1654: A color-filter chain kept the destination outside the shape

With two alpha-preserving filters, a shadow and `copy`, a blue rectangle on a
red canvas left red outside the rectangle. Chromium 158 clears the clip. The
single-filter exception of Phase 1629 did not extend to chains, though each
function in the measured chain preserves the alpha used to cast a shadow.

[Phase 1654](../phases/1654-chained-color-filtered-shadows-cover-the-clip.md)
handles chains exclusively of pointwise alpha-preserving color functions. A
1,078-reading trial mends 345 differences with no LOST; chains containing
opacity or spatial filters and clip-edge precision remain in the
[task](../tasks/1380-a-destination-reading-operation-stops-at-its-shape.md).
