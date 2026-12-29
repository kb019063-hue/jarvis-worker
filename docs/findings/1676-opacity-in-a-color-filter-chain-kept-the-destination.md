# Finding 1676: Opacity in a color-filter chain kept the destination

A `copy` with a canvas shadow and `opacity(0%) invert(100%)` left the red
destination and an unfiltered shadow here, where Chromium 158 clears the clip.
The pointwise-chain path of Phase 1654 excluded every chain with opacity, even
though one opacity scales the alpha and the remaining color filters preserve it.

[Phase 1676](../phases/1676-opacity-and-color-filtered-shadows-cover-the-clip.md)
handles a single opacity mixed with pointwise color filters. A 924-reading
trial mends 317 differences with zero LOST; multiple opacity or spatial
filters and precision remain in the
[task](../tasks/1380-a-destination-reading-operation-stops-at-its-shape.md).
