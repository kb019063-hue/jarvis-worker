# Phase 653 — GIF animation plays: the frame the moment asks for

Finding 653. The GIF decoder has composited every frame since it landed —
`GifDecoder::decode_frames` applies all four disposal methods and answers a
full-canvas image per frame — and the render path threw that away: the image
paint site answered `decode_bytes`, which is frame 0, for ever. A looping
banner painted its first frame and stayed there, on the page and in the PNG
reftest alike, and nothing in the tree measured the difference, because the
difference is *when* — and no test held a clock.

## What was missing was the playback, not the decoding

Three pieces, each useless without the others:

**A clock the paint reads.** `AnimatedImage` (new,
`include/litebird/render/AnimatedImage.hpp`) holds the composited frames, the
normalized per-frame delays, and the loop convention; `current_frame()` is a
pure function of the elapsed time. When `LITEBIRD_ANIMATION_CLOCK_MS` is set
it freezes that elapsed value — read once per process — so a render is a
function of the moment it answers, and an oracle renders the instant it names
without racing anything. When the variable is unset the clock is the steady
one, counted from the animation's `start_ms`.

**The frame the paint asks for.** Both image paint sites
(`src/render/PaintCommand.cpp` — the inline-fragment site and the image-node
site) answer `box->animation->current_frame()` when the box's element carries
an animation, and the still image when it does not. The renderers below needed
nothing: they receive a frame like any other image.

**A repaint that happens when the frame changes.** `BrowserShell::tick` dirtied
only when the event loop had work. A page with an animated image and nothing
else moving has no work between frames, so the animation would have painted
its first frame twice a second to a viewer who never sees it. `rebuild_layout`
now arms one timer for the whole page, at the earliest frame boundary among
the animations the tree carries (a finite stream past its last play arms
nothing), and the tick that fires it repaints as every timer's tick already
does. The timer is cancelled on shell teardown and re-armed by the next
rebuild; under a frozen clock it never arms, so the oracle's renders are
inert.

## The loop conventions, written from the stream's fields

| stream | plays | after |
| --- | --- | --- |
| NETSCAPE loop 0 | wraps for ever | — |
| NETSCAPE loop N | N + 1 (first showing plus N repeats) | holds last frame |
| no NETSCAPE extension | 1 | holds last frame |

A negative elapsed answers frame 0. A frame's *display* delay is its stored
delay, normalized up: a stored delay of 20 ms or less plays at 100 ms — the
stream stores hundredths of a second, so "as fast as possible" (0) and one
hundredth (10 ms) both land under the ceiling, and every browser paints such
frames at 100 ms rather than strobing.

## Where the animation lives

Not on the `LayoutBox` — that was the first sketch, and `tests/suites/423`'s
`sizeof(LayoutBox) < 400` guard refused it (the box went 392 → 408 bytes, and
the guard is right: a page of boxes should not pay for what almost none of
them carry). The animation is the *element's*: `Element::Rare` gained one
`shared_ptr`, set by the image loader, read by the paint through the box's
node. A rebuild finds the same `AnimatedImage` through the document's cache —
one per resolved URL, a data URI being its own immutable key — so two `<img>`
of one source animate in phase, and a relayout never restarts the clock.

## Verification

- **The oracle**, `tools/conformance/verify_gif_animation.py` (new, CI-enforced
  as `make verify-gif-animation`, also in `asan-verify`): it re-decodes every
  fixture with its own pure-Python GIF89a parser (headers, graphic control
  extensions, image descriptors, local colour tables, interlace, LZW with the
  deferred table growth the format actually uses) and composites by the
  stream's disposal rules. That decode must agree byte-for-byte with
  `tests/media/gif/corpus.json`'s references before the engine is compared at
  all — three opinions, and the engine is the third. Then it renders the
  engine at frozen instants and compares the painted 4×2 rectangle exactly:
  **42 checks, 0 failures**.
- **The corpus**, `tests/media/gif/` (new): six fixtures built by
  `tools/conformance/make_gif_corpus.py` with `gif_writer.py`, a pure-Python
  GIF89a writer (no image library in this sandbox, and the corpus must not
  depend on one): an infinite two-frame loop, a NETSCAPE loop of 1, a
  no-extension one-play stream, a 10 ms-delay stream that must play at 100 ms,
  a partial frame compositing over its predecessor, and a restore-to-background
  stream whose hole the page background shows through.
- **The suites**, `tests/suites/653-*.cpp` (new, six files, one `TEST` each,
  per the suite-per-file rule): the composited decode (delays raw, disposal,
  partial rectangles, transparent holes), the normalization, the loop
  semantics table above, that a single-frame GIF and a non-GIF answer no
  animation, that the paint clock freezes for the process, and that the
  element carries the animation, shares it between two `<img>` of one URI,
  survives a rebuild with the same clock, and paints frame 0 through the
  display list.
- **The red check**: with only the two paint sites stashed — the clock,
  decoder and loader all in place — the oracle fails **116 assertions**
  (every instant past the first frame paints frame 0's red where frame 1's
  green is expected). Restored, 0 failures.
- `make -j2 test`: **678/678** engine suites and **114/114** cross-origin
  checks. `make verify-gif-animation`: 42 checks, 0 failures.
  `tools/ci/check_suites.py`: ok, 288 suites are files of their own.

## What this is not

Still images (including single-frame GIFs) paint exactly what they painted
before — `decode_animation` answers nothing for fewer than two frames, and the
paint site takes the animation only when there is one. The AV1 picture decoder
that row 4 also waits for is a different session's work; the animated-GIF
corpus exercises the GIF decode path that already existed, and the
`verify_media_render.py` still-image oracle is untouched. The shell timer is
the whole-page earliest boundary, not a per-image scheduler: a page whose
animations desynchronize by design (they share a clock) still repaints at
every boundary, which is what a viewer sees. Animated WebP keeps its own
decoder and its own render path, which this phase did not touch.
