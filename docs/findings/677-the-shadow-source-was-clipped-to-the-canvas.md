# Finding 677 — The shadow's source was clipped to the canvas

**Severity:** every canvas shadow was the shadow of a clipped shape. A square
hung four pixels off the corner cast the shadow of its on-canvas remainder;
one wholly off-canvas cast nothing, no matter where the offset pointed — and
an offset *aiming* a shadow back at the bitmap from outside is not exotic, it
is the standard drop-shadow-outside-the-frame trick. The capture kept the
primitive's pixels in a canvas-sized pair of buffers, and `set_pixel_safe`
— the one function every painted pixel passes through — returned at its
bounds check before the capture ever saw a pixel past the edge. The blur was
canvas-sized too, which was the same mistake one layer down: a plane the size
of the bitmap for a shape the size of a handful of pixels.

**Found by reading row 62's two open items against the pipeline's edges.**
Both items described the same clipped-to-the-bitmap world view: the buffers
were canvas-sized (so nothing outside existed), and shapes outside could not
cast back in (so nothing outside mattered). The fix had to make the capture
believe in off-canvas pixels first; the bounding-box blur then falls out of
it, because a capture with an overflow has a bounding box that is not the
canvas, and blurring *that* is the whole item.

**The natural place was already there.** `set_pixel_safe`'s bounds-return
branch is where off-canvas pixels died; it is now where they are kept. The
record holds alpha alone — the blur consumes alpha, the shadow's colour comes
from `shadowColor` (Phase 557 pinned that), so colour is folded away at
record time — keyed `(y << 32 | x)`, composited source-over on re-record,
exactly what the on-canvas path would have composited. Filters read none of
it: they replay from the canvas-sized buffer, and a filter must not conjure
source pixels the primitive never drew (`drop-shadow` draws its own shadow
from the captured silhouette; feeding it off-canvas pixels would change
results for primitives that never cast a shadow at all).

**The painter loops were the subtle half.** Recording is not enough: the
loops that *enumerate* a primitive's pixels clamped their walks to the
bitmap, so the pixels that the capture now keeps were never even visited.
Each loop needed the same two-line idea — walk the primitive's own extent,
clipped to the shadow-relevant region — and each had its own way of getting
it wrong. `fill_rect` first walked the *region* instead of the rectangle and
painted the whole canvas blue; the 391 suite caught it within the hour,
which is the 391 suite doing exactly what it is for. The rasteriser's span
arithmetic reconstructed per-column coverage by clamping to the canvas; it
now walks the overlap of each span with each column — the same quantity, but
written so the span need not sit inside the bitmap — and flushes the
out-of-bitmap coverage into the capture after the scan. The boundary the
loops respect is not the canvas but the *reach*: a pixel farther than three
sigma from any reachable pixel cannot contribute, and recording it would
spend memory on a transparent pad. That is also what bounds the work when a
page fills a huge rect with an absurd offset: the offsets are clamped before
rounding, so the region — and every buffer sized from it — stays finite.

**Bounding-box blur is only safe because the reach is exact.** A padded
plane blurs identically to a canvas-sized one when every read past its edge
corresponds to a genuinely transparent pixel, which holds when the padding
is at least the kernel radius — three sigma, the truncation Phase 557
already chose. The equality suite asserts this the cheap way: the shadow of
an off-canvas square offset onto the canvas must equal, pixel for pixel, the
shadow of the same square drawn on-canvas with no offset — everywhere
outside the second square. No magic constants; a dropped, shifted or
double-counted source pixel disagrees somewhere in 576. The red run's
abort at `alphaAt(0,0)` is the clipped world saying the shadow is not there.

**What remains open on row 62 is not shadow machinery:** the seven text
properties are still `undefined`, and that is a bindings gap, not a
pipeline one.
