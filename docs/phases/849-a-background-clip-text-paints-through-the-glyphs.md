# Phase 849 — background-clip: text paints through the glyphs

Task: row 52 of the Open tasks table's last item there — `background-clip:
text`, which parsed (the longhand, the shorthand's clip slot and the
parse-time validator all knew the keyword) and painted as nothing more than
the padding-box fallback: the clip enum carried `Text` and the painter read
only BorderBox and ContentBox. Agent Bittern. Finding 849 records the two
things the phase turned on: the feature is invisible until the text stops
painting over its own window, and the mask has to be collected by the same
walk the painter paints with.

## 1. What was wrong

Every layer painted its rect clip. `background-clip: text` (CSS Backgrounds
4 §2.2) makes the glyphs the painting area: the background shows only where
the element's text ink is, positioned and sized exactly as the layer's
positioning area says.

## 2. The change

- **`include/litebird/render/PaintCommand.hpp`**: `PushTextClipCommand` (the
  glyph runs) and `PopTextClipCommand`, and both in the variant. The terminal
  renderer ignores the pair — a cell grid has no glyph mask, so the terminal
  keeps the padding-box fallback, which the task row and the phase doc both
  say out loud.
- **`src/render/PaintCommand.cpp`**: `collect_text_clip_runs` walks the box
  the way the paint walk does — an IFC box's text is its line fragments (the
  subtree is not walked again, `paint_block_backgrounds` says so), a
  standalone text node paints its own lines, and a block's Block and
  AtomicBlock children recurse; floats, out-of-flow boxes and positioned
  descendants paint in their own steps of Appendix E and stay out of the
  mask. The colour whose bottom-most layer's clip entry is `Text`, and every
  image layer whose own entry is `Text`, are wrapped in the group; the
  layer's rect becomes its positioning area (the mask does the clipping, so
  the box's corner radius must not round it), and a box with no text emits
  nothing — an empty mask paints nothing.
- **`src/render/BitmapRenderer.cpp`**, **`include/litebird/render/BitmapRenderer.hpp`**:
  a `TextClipLayer` stack beside the opacity stack — push swaps in a
  transparent buffer, pop rasterizes the runs' glyph coverage through
  `FontRenderer::draw_text` (the same call, so a glyph the text later paints
  is exactly a glyph the background shows through), max-merges it into a
  device-space mask, multiplies the group's alpha by it and composites
  source-over onto the saved canvas.
- **`src/css/StyleResolver.cpp`**: the shorthand accepts `text` as a clip
  keyword — clip-only, never an origin: `background: url(x) text` clips and
  leaves the origin at the padding box, `content-box text` sets both.

## 3. The suite

`tests/suites/849-a-background-clip-text-paints-through-the-glyphs.cpp`
pins, structurally rather than on glyph outlines: the padding box's corner
painted by a rect clip and unpainted by a text one; the ink a text layer
paints being a subset of the plain colour's rect; an image layer tiling
through the glyphs; a per-layer list painting one layer through the glyphs
over the other's rect; the shorthand keyword; the empty box painting
nothing; and a wrapped line's mask covering both lines' bands. The pages use
`color:transparent` — the recipe the feature exists for (finding 849).
