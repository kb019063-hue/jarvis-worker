# Finding 567 — the ring was square on a round box

**Severity:** wrong rendering, and a border that painted back what the
background had cut away. `border-radius` was honoured by the background and by
`overflow: hidden`, and by nothing else the border box paints.

**Found by:** reading `DrawBorderCommand`. It has carried a `border_radius`
field since the border painter was written, `PaintCommand.cpp` has filled it
in for the border command, and `BitmapRenderer`'s `DrawBorderCommand` branch
never read it — it mapped `arg.rect` and painted four rectangles. The outline
ring is the same command, and `PaintCommand.cpp` did not even set the field
for it. Row 46 of "Open tasks" has said "the ring is square on a rounded box"
since Phase 202; this was why.

**Repro:**

```html
<style>
  body { margin: 0 }
  .ring { width: 40px; height: 40px; border-radius: 12px;
          outline: 6px solid #f00 }
  .band { width: 40px; height: 40px; border-radius: 20px;
          border: 6px solid #f00 }
</style>
<div class="ring"></div>
<div class="band"></div>
```

The ring drew a 6px square frame around a 12px rounded box: four right-angle
corners floating clear of the curve. The band did worse — at a 20px radius the
border's own corners painted over the four corners the background had removed,
so the box came out square-cornered and 6px larger.

**What changed:** `BitmapRenderer` gained a `RingMask` that `set_pixel` applies
while a rounded `DrawBorderCommand` paints, trimming every band pixel to the
area between the outer curve (`border-radius`) and the inner one
(`border-radius - border-width`, floored at zero) with the same signed-distance
field — and the same anti-aliased fraction — as the background fill; and four
corner caps fill the pieces of that annulus the four straight rectangles never
reached, each pixel painted once. `PaintCommand.cpp` sets the outline ring's
outer curve to `border-radius + outline-offset + outline-width`, so an offset
ring is concentric rather than square-cornered further out. A square box takes
no mask at all, so its pixels are what they were.

**What this does not fix:**

- A curved band is filled in one flat tone: `groove`, `ridge`, `inset` and
  `outset` split their tones along a straight edge but not along a corner arc.
  The straight runs of those styles are unchanged.
- The terminal backend still approximates the compound styles in glyphs; a
  character cell has no sub-cell curvature to give, so the ring remains square
  in text output (row 46 keeps that clause).
- One `border-radius` per corner: the four-value syntax is not parsed, so all
  four corners are rounded by the same amount. That was already true of the
  background.
