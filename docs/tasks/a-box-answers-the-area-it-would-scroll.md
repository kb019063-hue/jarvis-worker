# A box answers the area it would scroll

**A box answers the area it would scroll**: `scrollWidth`/`scrollHeight` are the box's scrollable overflow — **Phase 1295** ([phase](docs/phases/1295-a-box-answers-the-area-it-would-scroll.md), [finding](docs/findings/1295-scrollwidth-answered-the-padding-box.md))

**Phase 1355** made the offsets real: `scrollLeft`/`scrollTop` keep CSS pixels
clamped to that area, `scroll`/`scrollTo`/`scrollBy` set them, a descendant's
`getBoundingClientRect` answers them, and one `scroll` event fires per change
([phase](../phases/1355-a-scroll-offset-moves-what-the-box-holds.md),
[finding](../findings/1355-the-offset-was-a-number-nobody-kept.md)). Still open
here: painting at an offset and clipping to it, `scrollIntoView`,
`behavior: "smooth"`, RTL's leftward origin, and the long unbreakable word that
does not reach the scrolling area.
