# Finding 1583: Opacity was not applied before the shadow

With a green offset shadow, `filter = 'opacity(0%)'` and `source-over`, this
engine still drew the green shadow where Chromium 158 drew nothing. Under
`copy`, the same draw also kept old pixels outside the source. The shadow was
painted from unfiltered capture and before the clip-wide guard.

[Phase 1583](../phases/1583-opacity-filtered-shadows-cover-the-clip.md) handles
one opacity filter before shadow replay, then applies shadow and source across
the clip. In a 616-reading Chromium trial it mends 145 differences with no LOST;
precision and the remaining filter kinds are explicitly open in the
[task](../tasks/1380-a-destination-reading-operation-stops-at-its-shape.md).
