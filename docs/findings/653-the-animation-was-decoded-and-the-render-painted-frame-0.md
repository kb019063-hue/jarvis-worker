# Finding 653 — The animation was decoded and the render painted frame 0

**Severity:** every animated GIF on the web painted as a still image. The
decoder composited all of it — `GifDecoder::decode_frames` ran the LZW stream
through every frame, applied all four disposal methods, and handed back a full
canvas per frame — and the render path took none of it: the image paint site
answered `ImageDecoder::decode_bytes`, whose contract is the *first composited
frame*, so the page showed frame 0 for as long as it was open. A progress
bar that never fills, a banner that never scrolls, and no test in the tree
able to say so, because what the page should show next is a question about
*when*, and nothing held a clock.

**Found by reading row 4 of the roadmap with the paint path open beside it.**
The row said the GIF decoder "decodes all frames with disposal handling but
the render path paints the first frame — animation playback is open", and the
gap decomposes into three pieces that are each useless alone: a clock the
paint reads, a paint that asks it, and a repaint that happens when the answer
changes. The middle one is one line per paint site; the outer two are where
the real decisions were.

**A render must be a function of a moment.** The clock is
`AnimatedImage::current_frame()`, a pure function of elapsed time. The one
trap was the oracle's: `LITEBIRD_ANIMATION_CLOCK_MS` cannot be "now" — the
paint derives its own `start_ms` from the wall clock at decode time, so a
frozen *wall* value would drift with every scheduling delay. It is a frozen
*elapsed* value: what `current_frame()` subtracts from the steady clock, the
variable names directly, and a render answers the same frame no matter when
it runs.

**A rebuilt layout must not restart the clock.** The first sketch carried the
animation on the `LayoutBox`, and two things went wrong with that. The small
one is measurable: `tests/suites/423`'s `sizeof(LayoutBox) < 400` guard
refused the 16 bytes (392 → 408), and the guard is right — the fix is not to
raise the budget but to notice the animation is not a box's property. The real
one is the clock: boxes are rebuilt on every relayout, so a box-carried
animation is re-decoded per rebuild, and `start_ms` — the wall-clock instant
the animation began — was reset every time. A page that relayouts would have
shown frame 0 for ever at a different layer. The animation lives on the
element (`Element::Rare`), which survives rebuilds, and the document cache
keeps one `AnimatedImage` per resolved URL — a data URI being its own
immutable key — so two `<img>` of one source share one clock and stay in
phase, and a rebuild finds the clock it started.

**A page that changes by itself must repaint by itself.** `tick` dirtied only
when the event loop had executed something; an animated image with no script
and no input gives it nothing, so the frame changes would land in a dirty
flag nobody read. The repaint is one timer for the whole page, armed by
`rebuild_layout` at the earliest frame boundary among the animations the tree
carries, firing into the same dirty flag every timer already drives. It re-arms
on the next rebuild and is cancelled on shell teardown; under a frozen clock
it never arms.

**The delay normalization is browser behaviour, not generosity.** A stored
delay of 0 means "as fast as possible" and the stream cannot say "faster than
a hundredth of a second" — writers who want speed write 0 or 1, and every
browser paints those frames at 100 ms rather than strobing. The corpus pins
it from both sides: the 10 ms fixture's expected instants are unreachable on
a raw-delay clock (elapsed 100 is frame 1 normalized and frame 0 raw; elapsed
250 is frame 0 normalized and frame 1 raw), so dropping the normalization
fails the oracle by construction.

Verified with the oracle at **42 checks, 0 failures** over six fixtures and
**116 red assertions** with only the paint sites reverted; six suite files
(`tests/suites/653-*.cpp`) hold the decode, the loop table and the element
wiring; **678/678** engine suites.
