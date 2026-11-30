# Phase 620: clip the shadow where it lands

The capture that supplies both Canvas shadows and filters clipped source pixels
before storing them, and replay clipped them again. A shape outside a clip
therefore could not cast a shadow into it, and a shape at a fractional clip
edge had its coverage squared. The same early clip also prevented a
`drop-shadow` filter from moving a source into the clip.

`set_pixel_safe` now defers clipping while a capture is active; the existing
normal compositing path clips each replayed shadow and source pixel at its
actual destination. Uncaptured drawing remains clipped as before. The canvas
bitmap itself still bounds the capture: a source outside the bitmap cannot
cast a shadow back into it. Bounds-sized captures, fractional shadow offsets,
and the broader Canvas shadow/filter compositing order remain separate work.

The single unit suite checks both HTML and Offscreen canvases, positive and
negative offsets, source and shadow exclusion, empty clips, transparent paint,
fractional coverage, a semitransparent overlap, `drop-shadow` filters,
transforms and save/restore, path fill, image, and text. The first assertion
fails on the original implementation. At a half-pixel edge normal and captured
opaque blue now both read alpha 128, not 128 versus 64; the overlapping
translucent case reads RGBA 109,0,146,112, also measured in Skia.

`tools/conformance/verify_canvas_shadow_clip.py` compares 32 independent sharp
rectangle/offset/clip cases (16,384 alpha pixels) with Skia: all agree. Skia is
an independent implementation, not a browser. This oracle does not compare blur,
text glyph rasterization, or fractional edges; those are not claimed as fully
measured. The Canvas buffer-bound defect from Phase 614 is not fixed here.

Reverting the one clipping condition makes the suite fail and reduces the
Skia matrix from 32/32 to 12/32; the fractional-edge capture falls from alpha
128 to 64. Restoring the fix passes both again. A blurred impulse is also
checked against the existing Phase 557 Gaussian weights, with the near-side
pixel outside the clip remaining transparent.

Local checks: all 647 unit suites; focused `asan-suite`; `make fuzz`; tree
construction 1973/1973; JS 1153/1158; DOM 678/678; URL 1188/1188; XML
1718/1718; WPT 9570/9824 with no unexpected failures; tree and XML
differentials; render 71/72 plus one recorded known failure, 41/41 additional
reftests, and Canvas data URL 45016/45016. One earlier full-unit run was
killed during the deepest suite while the sanitizer build was competing for
memory; it passed when rerun after the build, serially. Full sanitizer and
deep checks are CI's, not sandbox jobs.
