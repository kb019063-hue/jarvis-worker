# A box answers the area it would scroll

**A box answers the area it would scroll**: `scrollWidth`/`scrollHeight` are the box's scrollable overflow — **Phase 1295** ([phase](docs/phases/1295-a-box-answers-the-area-it-would-scroll.md), [finding](docs/findings/1295-scrollwidth-answered-the-padding-box.md))

**Phase 1355** made the offsets real: `scrollLeft`/`scrollTop` keep CSS pixels
clamped to that area, `scroll`/`scrollTo`/`scrollBy` set them, a descendant's
`getBoundingClientRect` answers them, and one `scroll` event fires per change
([phase](../phases/1355-a-scroll-offset-moves-what-the-box-holds.md),
[finding](../findings/1355-the-offset-was-a-number-nobody-kept.md)). Still open
here: painting at an offset and clipping to it, interpolated
`behavior: "smooth"`, RTL's leftward origin, and the long unbreakable word that
does not reach the scrolling area.

**Phase 1373** implements immediate `scrollIntoView`: default/boolean and
block/inline dictionary alignment through nearest/all ancestor scrollports,
including the viewport, scroll margins/padding, zoom and shadow hosts
([phase](../phases/1373-scroll-into-view.md),
[finding](../findings/1373-scroll-into-view.md)). Its Chromium trial is
570 snapshots, 412 mended, zero lost in the main fixture; a separate control
exposes one loss through the existing transformed bounding-rect fault. The
person classified this as an existing fault by another door, permitted to land
with a lander-written row. Its remaining boundaries are
transformed/logical geometry, smooth animation and
interruption, scroll snap and cross-document boundaries in the
[new follow-up](1373-scroll-into-view-boundaries.md). Painting/clipping and
sticky work remain separate claims, not part of this phase.
