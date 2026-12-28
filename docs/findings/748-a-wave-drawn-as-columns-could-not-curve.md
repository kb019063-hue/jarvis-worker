# Finding 748 — a wave drawn as columns cannot curve

Status: **resolved** for the `wavy` line. Phase 748,
`docs/phases/748-a-wavy-decoration-is-a-curve.md`.

## The finding

`text-decoration-style: wavy` was painted as a walk of one-pixel rectangles
whose height was a stroke and whose top edge followed a sine. Two quantities
were quantised at once — the column to a whole pixel in `x`, and the
rectangle's top edge to a whole pixel in `y` — so the shape the sine described
could not survive to the picture. The UA's amplitude is half a stroke, so at
the default thickness the entire wave is **half a pixel**: both quantisations
are larger than the signal. The line was two flat rows, and at any thickness
it was a hard-edged staircase with **one ink tone** and no partial coverage.

## Why nothing noticed

The decoration suites counted rectangles and checked each against its own
baseline arithmetic, and one of them asserted a wavy line had at least ten of
them — the *representation* was the assertion, so the shape could not fail.
There was also no way to see the wave in a diagnostic: `--dump-paint` printed
an arm for every command type except the new one, so a wave printed nothing,
and a line that prints nothing looks like a line that is not there. Measuring
the rendered pixels (distinct ink tones, and the travel of the ink's centre)
is what made the difference visible: 230 rectangles with 1 tone before, 1
command with 53 tones after.

## The rule it breaks

CSS Text Decoration 3 §2 says a wavy line's shape is the UA's choice, so the
standard does not name a curve — but it does say the line is *wavy*, and a
0.5px amplitude delivered as two flat rows is not. The engine was also the
only thing in this area keeping a shape that could not be anti-aliased: every
other curve in the renderer (rounded corners, shadows) is a distance field.

## The fix

A `DrawWaveCommand` carrying the centre line, amplitude, period and
thickness, rasterized by `BitmapRenderer::wave_centerline_distance`: the
distance from a pixel to the sine's centre line, turned into one pixel of
edge coverage around half the stroke. Coverage is what makes the crests
round, and it is what a rectangle per column could never carry.

## What it still costs

- **The distance is sampled, not solved.** Three crests near the point are
  each refined by 41 samples, so a pixel costs ~123 sine evaluations. A wave
  is a short span of ink, so this has not shown up in any measurement; a
  closed form (the distance to a sine has none) is not available.
- **A run restarts the phase.** Two adjacent runs of the same wave each begin
  at a crest; browsers differ on this and CSS does not say.
- **`text-decoration-skip-ink` is absent**, so a wave crosses descenders.
