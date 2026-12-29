# Finding 1550: A shadow stopped destination-reading compositing at the shape

Phase 1380 cleared the whole clip for five compositing operations, but disabled
its guard when a shadow colour was present. A shadowed draw therefore left old
pixels outside the shape. Chromium 158 instead applies the shadow and source as
separate clip-wide passes for `source-in`, `source-out`, `destination-in` and
`destination-atop`; its `copy` path leaves only the source in the clip.

[Phase 1550](../phases/1550-shadow-composites-cover-the-clip.md) installs guards
at replay and records independent browser/main/candidate trials: 57 of 79 and
72 of 74 differing answers mended, with no LOST in either. It leaves filter,
blur and fractional clip differences explicit in the
[task](../tasks/1380-a-destination-reading-operation-stops-at-its-shape.md).
