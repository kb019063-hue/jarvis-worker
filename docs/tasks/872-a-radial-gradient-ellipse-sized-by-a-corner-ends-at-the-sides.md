# An elliptical radial gradient sized by a corner ends at the sides: the default `radial-gradient(a, b)` is too small by √2

**Done in Phase 872** ([phase](../phases/872-a-corner-sized-radial-ellipse-passes-through-its-corner.md),
[finding](../findings/872-the-corner-sized-ellipse-took-the-sides-radii.md)):
`sample_radial_gradient` gives a corner-keyword ellipse the side keyword's
aspect ratio and scales it through the corner — rx² = px² + py²·r² with
r = rx₀/ry₀, ry = rx/r (CSS Images 3 §3.2.1) — so the default
`radial-gradient(red, blue)` ends 141.42 x 70.71 in the 200x100 box, not
100 x 50. The task's own repro answers the standard at (150, 50):
rgb(164, 0, 91), where it read rgb(126, 0, 129). The circle keywords needed
nothing; the pinned pins of Phase 797's suite were all circles, sides or
explicit radii and none moved; the terminal painter takes a gradient's first
stop only and samples no shape, so it was untouched. Suite 797's block 8
pins the standard's pairs, and the task's file was renamed from `868-` to
this phase's number as the #728 precedent has it.

**Still open:** nothing from this row. Since Phase 797 a `radial-gradient()` background is painted.
A circle of any size and an ellipse sized by a side or by two lengths are
exact. An ellipse sized by a corner is not, and that is the default:
`radial-gradient(red, blue)` is `ellipse farthest-corner`. CSS Images 3
§3.2.1 gives such an ellipse the aspect ratio it would have under
`farthest-side` (or `closest-side`) and sizes it "so that it exactly meets"
the corner; here it gets the side's radii as they are, so the last stop is
reached at the sides and the corners are flat colour. In a box whose centre
is the gradient's, the radii are too small by √2.

Measured on 6 December 2026 by the landing session on `main` at `e145cf2`,
boxes of 200 by 100 px, `radial-gradient(SHAPE, rgb(255,0,0), rgb(0,0,255))`,
seven pixels of each read from `--render-png` against the standard's
arithmetic, a channel allowed to be 8 off:

| SHAPE | radii by the standard | radii here | |
| :--- | :--- | :--- | :--- |
| (none), `ellipse`, `farthest-corner`, `ellipse farthest-corner` | 141.4, 70.7 | 100, 50 | off by up to 56 |
| `ellipse closest-corner` | 141.4, 70.7 | 100, 50 | off by up to 56 |
| `ellipse farthest-corner at 50px 25px` | 212.1, 106.1 | 150, 75 | off by up to 65 |
| `ellipse closest-corner at 50px 25px`, `closest-corner at 150px 75px` | 70.7, 35.4 | 50, 25 | off by up to 73 |
| `circle` with `closest-side`, `farthest-side`, `closest-corner`, `farthest-corner`, `30px at 40px 40px`, `at left top`, alone | | | exact, 0 off |
| `ellipse closest-side`, `ellipse farthest-side at 50px 25px`, `ellipse 80px 20px` | | | exact, 0 off |

For the default in that box, the pixel at (150, 50) is `rgb(126, 0, 129)`,
half way along the ramp, where the standard has `rgb(164, 0, 91)`; the last
stop is reached at x = 199 where the standard reaches it only in the corner.

Not a step back: before Phase 797 no radial gradient was painted. The suite
of Phase 797 pins the default as it is drawn ("the farthest-corner default"),
and its write-up says the values were "cross-checked against an independent
walk of the same arithmetic", which is the arithmetic that leaves the step
out: that assertion changes with the mend.

How it was seen:

```
printf '<!doctype html><body style="margin:0"><div style="width:200px;height:100px;background:radial-gradient(rgb(255,0,0), rgb(0,0,255))"></div>' > /tmp/radial.html
build/litebird --render-png /tmp/radial.png /tmp/radial.html
python3 -c "import sys; sys.path.insert(0, 'tools/conformance'); from render_check import read_png; print(read_png('/tmp/radial.png').at(150, 50))"   # (126, 0, 129, 255); the standard: 164, 0, 91
```

## Files

`src/render/BitmapRenderer.cpp` (`sample_radial_gradient`: for an ellipse
under a corner keyword, the side radii scaled so that the ellipse passes
through that corner), the suite of Phase 797 (its pinned default), and the
terminal's painter if it samples the same way.

## Described in

CSS Images 3 §3.2.1 (`closest-corner`, `farthest-corner`: "given the same
aspect ratio it would have if closest-side were specified, but sized so
that it exactly meets the closest corner"); Phase 797.
