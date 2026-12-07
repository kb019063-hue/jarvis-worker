# Phase 872 — a corner-sized radial ellipse passes through its corner

**Finding:** [`docs/findings/872-the-corner-sized-ellipse-took-the-sides-radii.md`](../findings/872-the-corner-sized-ellipse-took-the-sides-radii.md)

Since Phase 797 a `radial-gradient()` background is painted, but a
corner-keyword *ellipse* — and the grammar's default `ellipse
farthest-corner` is one — took the side keyword's radii as they are, so the
last stop was reached at the sides and the corners were flat colour: the
default `radial-gradient(red, blue)` in a 200x100 box was √2 too small, and
its mid-ramp pixel read `rgb(126, 0, 129)` where the standard says
`rgb(164, 0, 91)`. The landing session measured it on 6 December and left
the row, the repro and the table this phase answers.

## What changed

`src/render/BitmapRenderer.cpp` (`sample_radial_gradient`): a corner keyword
now does what CSS Images 3 §3.2.1 says — the ellipse gets the aspect ratio
it would have under the corresponding side keyword, sized so that it exactly
meets the corner. With r = rx₀/ry₀ the side radii's ratio and (px, py) the
corner's offsets from the centre, an ellipse of that ratio through the
corner has rx² = px² + py²·r² and ry = rx/r. Closest-corner takes the minima,
farthest-corner the maxima; the circles keep the corner distance they always
had (the measurements had them exact), and the degenerate guard after the
switch still answers the last stop for a zero or non-finite radius.

Everything the landing session's table measured as exact is untouched: the
sampler's other branches are verbatim, and the terminal painter takes a
gradient's first stop only — it samples no ending shape, so there was
nothing to mend there.

## The suite

`tests/suites/797-a-radial-gradient-background-paints-its-ending-shape.cpp`
grows block 8: the standard's arithmetic pinned on the pixel centres — the
default ellipse at (150, 50) → (164, 91) and (199, 50) → (76, 179), the last
stop at the corner (199, 99) → (2, 253) and nowhere before it, and
`closest-corner at 50px 25px` at (75, 37) → (126, 129). None of the suite's
earlier pins moved: they hold circles, side keywords and explicit radii,
which the measurements (and now the run) had exact — the task had allowed
for the pinned default changing, and the pinned default is a *circle*, which
was never wrong.

## Checks

```
printf '<!doctype html><body style="margin:0"><div style="width:200px;height:100px;background:radial-gradient(rgb(255,0,0), rgb(0,0,255))"></div>' > /tmp/radial.html
build/litebird --render-png /tmp/radial.png /tmp/radial.html
python3 -c "import sys; sys.path.insert(0, 'tools/conformance'); from render_check import read_png; print(read_png('/tmp/radial.png').at(150, 50))"
    → (164, 0, 91, 255); the task's oracle for the standard

make test    853 suites (852 on main, and this suite's block 8 the new one)
```
