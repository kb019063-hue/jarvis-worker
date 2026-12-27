# A sticky box sticks to its scrollport

**A sticky box sticks to its scrollport**: `position: sticky` is a real position
— in flow like `static`, a containing block and a layer like `relative`, and
shifted towards its scrollport's sticky view rectangle by the smallest offset
that brings it inside, clamped to its containing block — **Phase 1367**
([phase](docs/phases/1367-a-sticky-box-sticks-to-its-scrollport.md),
[finding](docs/findings/1367-sticky-was-a-word-the-cascade-dropped.md)).

Still open beneath it: nothing is painted at the shift (the renderer draws the
layout's boxes), the viewport as a sticky scrollport, `top` and `bottom` named
together, and a sticky box under a transformed or `zoom`ed ancestor.
