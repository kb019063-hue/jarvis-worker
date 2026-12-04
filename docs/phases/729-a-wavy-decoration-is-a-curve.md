# Phase 729 — a wavy decoration is a curve, not a staircase

Task: row 47's last open item, "`wavy` is sampled, not curved"
(`docs/tasks/all-three-text-decoration-lines-are-painted-since-phase-217.md`).
Finding 729; agent Auk.

## 1. What the row was asking for, in the numbers

The painter walked a wave as a column of one-pixel rectangles
(`stroke_decoration_line`, `src/render/PaintCommand.cpp`):

```cpp
const float period = 4.0f * t;                    // four strokes
for (float p = 0.0f; p < width; p += 1.0f) {
    const float top = y + 0.5f * t * std::sin(two_pi * p / period);
    rect(x + p, top, std::min(1.0f, width - p), t, 0.0f);
}
```

The UA's amplitude is **half a stroke**, so at the default thickness the whole
wave moves half a pixel, and the columns quantise it twice: once to 1px in `x`
and once to the rectangle's whole-pixel top edge in `y`. Rendered at 16px
(where the amplitude is a visible 8px) the old line was **one ink tone** — a
hard-edged staircase with no partial coverage at all — and at 1px it collapses
to two flat rows. That is what "sampled, not curved" meant in the flesh.

## 2. The change

`wavy` is now a **`DrawWaveCommand`** — geometry, not a list of rectangles —
carrying its centre line, amplitude, period and thickness. `BitmapRenderer`
strokes it with the same distance-to-shape technique its shadows already use:
`wave_centerline_distance` gives the distance to the sine's centre line and
the coverage is that distance against the half thickness, one pixel wide, so
the crests are round at any thickness.

**Three crests are tried, not one.** The first version of the distance
function fixed the crest from the point's own column and sampled around that
one alone. That is right only where the point is nearly under a crest and
wrong by a whole amplitude at the trough: the rendered line came out *flat*,
with the wave's amplitude never appearing, which is how the bug showed up —
`--dump-paint` said the command was there with `amplitude=8` while the picture
was a two-row line.

**Two more defects were found by measuring rather than by reading:**

- `static_cast<float>(n + i)` with a float `n` of `-0.0` and an integer `i` of
  `1` is exactly `1.0f`, while the intended arithmetic is an integer crest
  index. The index is now an `int` from `std::lround` and the addition is
  integer.
- the sampling grid has to span every crest near the point (`i` in `[-1, 1]`,
  `u0` recomputed per candidate), which is what the first version got wrong.

The final function is checked by a standalone probe before it went in: over
234 columns of a period-64, amplitude-8 wave, the distance to a point on the
curve is at most **0.00003 px** with no misses, and a point one amplitude off
the curve stays ~8px away.

## 3. What was measured

| | old columns | this phase |
| :-- | ---: | ---: |
| display-list commands for one wavy line | 230 `DrawRect` | 1 `DrawWaveCommand` |
| distinct ink tones at 16px | **1** | **53** |
| vertical travel of the drawn centre line | 16.00 px | 16.00 px |

The ink-tone count is the number that says "curve": one tone means every
pixel is either fully the line's colour or not painted at all, which is a
staircase; 53 tones means the edges carry partial coverage.

## 4. Choices, and what was done

- **One display-list command instead of many.** A wave is one stroke of one
  curve, so it is one command; a run that changes style still splits, because
  that is `LineDecorationRun`'s job and it is unchanged.
- **The rasterizer, not the painter, decides the paint.** The painter emits
  geometry; the bitmap backend strokes it. That is what lets the crests stay
  round when the thickness changes, and it is why the flat styles are
  untouched.
- **`--dump-paint` learned the command.** It had no arm for `DrawWaveCommand`,
  so a wave printed nothing at all — a diagnostic that hid the very thing
  being measured. It prints the geometry now.
- **Suite 611 was updated, not worked around.** It asserted
  `wave.size() >= 10` one-pixel rectangles, which is the representation this
  phase replaces; it now reads the wave's geometry, and its shorthand cases
  read colour and thickness from the `DrawWaveCommand`.

## 5. Verification

- `tests/suites/729-a-wavy-decoration-is-a-curve.cpp`: one wave and zero
  rectangles; amplitude/period/thickness in the UA's ratio; the centre line's
  crest and trough against its own sine; a thick stroke sweeping more than two
  whole-pixel rows; dashed and solid lines still emitted as before.
- **Bite proof:** with `stroke_decoration_line`'s `wavy` arm reverted to the
  column loop, the suite fails on `waves.size() == 1`; restored, it passes.
- `make -j2 test`: **760 engine test suites passed**, plus 114 cross-origin
  checks. Suites 611, 633, 681, 683 (the decoration family) all pass.
- Rendered PNGs compared before and after by pixel analysis, not by eye: the
  53-vs-1 ink-tones table above is from those images.

## 6. What is still open

- **The wave's phase across a run.** A wave restarts at each decoration run,
  as it did before; CSS does not require one phase across a whole line, and no
  browser agrees with another on it. Not asserted.
- **`text-decoration-skip-ink`** is still absent, so a wave crosses descenders
  where a browser would break it.
- Row 47's other open item — propagated block-origin decorations emitted per
  text fragment — is untouched here.
