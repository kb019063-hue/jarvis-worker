# Finding 1180 — a picture's identity travels with the style

**Status: fixed** for the `url()` layers of a real inline element — a `<span>`'s
own background image, on a box of its own and across the lines it wraps into —
and for the positioned-repeat phase wrap the shared tiler was missing, on
blocks as well as inlines. What is left of an inline box's background is in two
rows, each a file `docs/tasks/1180-….md`.

**Severity:** every real inline element with a `url()` background image painted
no picture, on `main` (`57654dcc`) as with Phase 1153, which carried the
layers to the fragments but left the painter with no way to name the element
whose images to paint. On the landing session's `inline-wrap.html` 1,236 pixels
of 800×600 differed from Chromium 158.0.0, every one of them a tile pixel
where the browser has the host's cell colour. The positioned-repeat phase wrap
was a second, engine-wide fault: `repeat 8px 4px` on a 60px block left its
first four rows and first eight columns bare on `main` as here.

**Found by:** the landing session, on 13 December 2026, on the page
`inline-wrap.html` (the last host a real `<span>` beside five with a generated
box); the watch's return ruled the unpainted picture was `main`'s fault and
was to be mended in a pull request of its own. This is that pull request.

**What changed:** `InlineFragment::background_box` names the enclosing inline
box whose merged style carries the background (`collect_items` sets it only
where it applies the box's background, and copies the eight tiler families into
the merged style). The line painter pre-scans `real_first_fragment` /
`real_last_fragment` maps, merges the fragments sharing a `background_box` into
one band per line, widens the band by the padding (vertical pads on every line,
the start and end pads sliced to the box's first and last fragments), and paints
the box's images (`box_background_images(*frag.background_box)`) over that band,
carried across the box's earlier lines. `emit_background_tiles` wraps a
positioned `repeat`'s phase so the band is covered from the box's own edge.

**Held against the browser:** the trial pages `pic.html`, `pic2.html` and
`blocks.html` match Chromium 158.0.0 to the flat tile pixel (0 differ) on 17
December 2026; `tools/conformance/diff_render.py` across the 78-page suite is
**78 pages, 0 differ, 0 errors, tolerance 0**; all 1066 engine suites pass and
the new suite is clean under the sanitizer.

**Still open (recorded as findings, not regressions of this phase):**

- a real inline's `background-clip: text` paints the bare band where Chromium
  158 paints the picture through the glyphs — the block path already clips to
  text, deferred to a row of its own;
- `background-position: 25% 75%` on a band whose width lands on a fraction of a
  pixel antialiases the tile's edges in Chromium 158 and snaps to whole pixels
  here — and the same rasterizer property shows on a plain block, so it is not
  an engine bug.
