# Finding 941: Resizing a canvas only replaced its bitmap and left 2D context state behind

**Phase:** `docs/phases/941-canvas-resize-resets-context.md` (PR #941).
**Task:** `docs/tasks/935-setting-a-canvas-width-does-not-reset-the-transform.md`.

## Defect

Assigning `c.width` or `c.height` (including `c.width = c.width`) invoked `CanvasRenderingContext2D::resize()`, which dropped `m_clip_mask`, set `m_origin_clean = true`, and reallocated `m_image`, leaving the transformation matrix, current default path, drawing state stack, styles, gradients/patterns, shadows, text properties, `filter`, and the four shadowed own JS properties (`fillStyle`, `strokeStyle`, `lineWidth`, `globalCompositeOperation`) intact. Content-attribute mutations (`setAttribute`, `removeAttribute`, `toggleAttribute`, `Attr.value`) bypassed `resize()` entirely. Additionally, `CanvasRenderingContext2D::reset()` did not clear `filter_source`/`filter_list`, off-canvas capture state, or `m_image->pixels`.

## Resolution

Split `reset_drawing_state()` (including `filter` and off-canvas capture reset) from `reset()` (which also zeros `m_image->pixels`), hooked no-namespace `<canvas>` `width`/`height` attribute mutations via `note_canvas_attribute_changed()`, synced the four mirrored own JS properties on reset, and reset 2D state on `OffscreenCanvas.width`/`height` writes while keeping `OffscreenCanvas.transferToImageBitmap()` bitmap-only to match Chromium 158.

## Non-goals / pre-existing differences left untouched

- `shadowColor` getter serialization (`rgba(0,0,0,0.000000)` vs `rgba(0, 0, 0, 0)`).
- WebIDL unsigned-long reflection edge cases on `HTMLCanvasElement.width`/`height` setters for negative numbers and `Infinity`.
