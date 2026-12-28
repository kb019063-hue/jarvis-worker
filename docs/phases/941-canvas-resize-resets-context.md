# Phase 941: Setting a canvas's `width` or `height` resets its 2D rendering context

**Finding:** `docs/findings/941-canvas-resize-resets-context.md` (PR #941, task `docs/tasks/935-setting-a-canvas-width-does-not-reset-the-transform.md`).

## Summary

Per HTML §4.12.5.1.1 ("setting bitmap dimensions" / "reset the rendering context to its default state"), assigning a canvas's `width` or `height` — or setting, changing, or removing the no-namespace `width`/`height` content attribute — to any value including its current one replaces the output bitmap with a fresh origin-clean transparent black buffer and resets a 2D rendering context to its default state.

## Root causes found

1. `HTMLCanvasElement`'s `width`/`height` IDL setters called `CanvasRenderingContext2D::resize()`, which only cleared `m_clip_mask`, set `m_origin_clean = true`, and reallocated pixels; it left the CTM, current path, saved state stack, and every drawing state property unchanged.
2. Changing or removing a `<canvas>` element's `width`/`height` content attributes (`setAttribute`, `setAttributeNS(null, …)`, `removeAttribute`, `removeAttributeNS(null, …)`, `toggleAttribute`, `Attr.value`) did not notify the canvas context at all — neither resizing the backing store nor resetting the 2D context.
3. The four own JS data properties mirrored onto the 2D context wrapper (`fillStyle`, `strokeStyle`, `lineWidth`, `globalCompositeOperation`) shadowed live `JsValue::get_property` reads and needed to be resynced after a resize reset, just as `ctx.reset()` does.
4. `CanvasRenderingContext2D::reset()` omitted `filter_source` (`"none"`), `filter_list`, off-canvas capture state (`m_captured_off_pixels` and capture bounds), and step 1 of the spec (clearing `m_image->pixels` to transparent black).
5. `OffscreenCanvas.width`/`height` setters also omitted the 2D state reset and wrapper sync, while `OffscreenCanvas.transferToImageBitmap()` must keep calling `resize()` alone (Chromium 158 preserves the 2D transform and `fillStyle` across `transferToImageBitmap()`, only clearing the bitmap).

## Changes

- `include/litebird/render/Canvas2D.hpp`, `src/render/Canvas2D.cpp`:
  - Split `CanvasRenderingContext2D::reset_drawing_state()` out of `reset()`.
  - Reset `filter_source` (`"none"`), `filter_list`, `m_captured_off_pixels`, and capture bounds in `reset_drawing_state()`.
  - Clear `m_image->pixels` to transparent black in `reset()` before calling `reset_drawing_state()`.
  - Kept `resize(int, int)` focused on bitmap replacement (`m_clip_mask.clear()`, `m_origin_clean = true`, `allocate(w, h)`) so `OffscreenCanvas.transferToImageBitmap()` and layout callers do not reset 2D drawing state unexpectedly.
- `include/litebird/js/DomBindings.hpp`, `src/js/DomObserverBindings.cpp`:
  - Added `note_canvas_attribute_changed(Realm&, Element&)` and wired it in `note_attribute_changed()` for no-namespace `width`/`height` changes and removals on HTML `<canvas>` elements.
- `src/js/DomHtmlBindings.cpp`:
  - Extracted `sync_canvas_2d_reset_properties()` and shared it between `install_canvas_reset()`, HTML `<canvas>` attribute changes, and `OffscreenCanvas` `width`/`height` setters.
  - Added `canvas_attribute_dimension()` and `reset_canvas_for_attribute_change()`, preserving WebGL contexts (`contextKind != "2d"`) as bitmap-only resizes while resetting 2D drawing state and syncing the cached `"context2d"` wrapper slot.
  - Routed `HTMLCanvasElement`'s `width`/`height` IDL setters through the same attribute-change hook (with a fallback only if `el`'s own realm is absent or torn down).
  - Reset 2D state and synced `context_obj` in `OffscreenCanvas.width`/`height` setters while leaving `transferToImageBitmap()` bitmap-only.
- `tests/suites/941-canvas-resize-resets-context.cpp`:
  - Covers the task 935 repro (same and changed dimensions), every 2D drawing state field, painted effects, gradient/pattern resets, `Path2D` survival, post-resize `save()`/`restore()`, `ctx.reset()` filter & bitmap clearing, all attribute mutation entry points (and negative cases), bitmap expansion via `setAttribute`/`removeAttribute`, zero & over-budget sizes, tainted-canvas cleanup, WebGL drawing buffer resizing, cross-document/SVG `<canvas>`, `OffscreenCanvas` reset vs `transferToImageBitmap()`, and direct C++ `reset_drawing_state()`/`reset()`.

## Verification against Chromium 158

Measured with `tools/watch/try.sh` comparing unmodified `main` (`014eabf`) vs this branch against live Chromium 158:
- `canvas_reset`: 96 lines — `main` 89 differing, branch 2 differing (`mended 87, LOST 0`); 29 cases — `main` 5 matching, branch 27 matching (`LOST 0`). The 2 remaining lines are pre-existing `shadowColor` formatting (`rgba(0,0,0,0.000000)` vs `rgba(0, 0, 0, 0)`) after resetting to transparent black.
- `edge`: 17 lines — `main` 15 differing, branch 3 differing (`mended 12, LOST 0`). The 3 remaining lines are pre-existing negative/`Infinity` unsigned-long IDL reflection on `width`/`height` (transform and `fillStyle` reset on all 3).
- `more`: 35 lines — `main` 27 differing, branch 0 differing (`mended 27, LOST 0`); 27/27 cases match (`LOST 0`).
- `extra`: 8 lines — `main` 5 differing, branch 0 differing (`mended 5, LOST 0`); 3/3 cases match (`LOST 0`).
- Combined: 156 lines measured against Chromium 158 — **131 mended, 0 lost**.
