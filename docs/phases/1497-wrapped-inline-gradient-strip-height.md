# Phase 1497: the wrapped inline gradient strip carries width, not height

Task [1106, row 121](../tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md):
the height of a wrapped inline box's gradient strip was untested for vertical
and angled ramps. Phase 1153 had established the horizontal strip; this phase
measures the remaining geometry and keeps the generated-inline painter from
overwriting it.

## Measurement

The oracle is Chromium 158.0.0 (`build/reference`), at 800x600 with device
scale 1. The deterministic trial pages use a 200px host and a 16px/20px
monospace span with the text `ab cd ef<br>gh ij`. On the measurement host the
content band is 19 rows high and the two line widths are 77px and 48px, so the
stacked strip is 125px wide. The generated counterpart uses
`span::before` with `content: "ab cd ef\A gh ij"` and `white-space: pre-line`.

All colours below are the flat red/blue pixels of a 50% hard stop; text is
transparent. The trial compared Chromium's PNG with the engine's PNG, not a
reading of the engine's own layout dump.

| gradient | Chromium measurement | consequence |
| :--- | :--- | :--- |
| `to bottom` | line 1 is red on rows 0–8 and blue on 9–18; line 2 is red on 20–28 and blue on 29–38 | each line resolves the ramp against its own 19-row band; the height is not 19+19 |
| `45deg` | line 1's first row is red through x52 and blue from x53; line 2 is blue throughout | the ramp uses the 125px stacked width and carries x by 77px on line 2, while retaining the current 19px band height |
| `315deg` | the samples `(71,0)` and `(70,1)` are blue | a sample mathematically on the hard stop takes the later stop; intermediate float rounding must not move it to red |

The equivalent generated-inline pages have the same measurements. Before this
phase, the generated painter emitted a second gradient rectangle per line
(`77px` wide on line 1 and `48px` on line 2), overwriting the real-fragment
painter's correct 125px strip. Vertical happened to look right because its
projection does not use width; horizontal and angled ramps did not.

A hard-stop matrix over the cardinal directions and 30, 45, 60, 120, 135,
150, 225 and 315 degree ramps, plus the deterministic real/generated pages and
simple `<br>` line-height variants, is exact after the two mends below except
for the pre-existing `br40-hard` case documented in the finding. Smooth ramps
were used to inspect the geometry as well, but are not used for exact colour
assertions here: the engine's existing interpolation rounding is a separate
issue.

A sweep of 113 saved probe pages compared a clean `HEAD` build, this build,
and Chromium. No page that matched Chromium on `HEAD` regressed; 20 pages
changed from mismatching to exact. The remaining mismatches are the pre-existing
`br40-hard` case, the generated text-clip case, and smooth-interpolation cases.

## Rule and changes

A wrapped inline gradient strip has:

- **width:** the sum of the browser-snapped widths of its line bands;
- **horizontal carry:** the widths of the box's earlier lines;
- **height:** the current line band's content-area height, not the sum of the
  lines' heights and not a line-box union;
- **vertical origin:** the current band's own top, with no vertical carry.

The real-inline painter already had the width, carry and clip. The generated
painter now uses that same `GradientBand` geometry. Generated fragments are
excluded from the real-fragment gradient lambda when the generated painter
owns the box, so there is one gradient paint rather than a second per-line
rectangle on top. The generated guard is keyed by `(run, layer index)`, which
keeps multiple gradient layers and the existing `background-clip: text`
branch available instead of painting only the first layer.

`src/render/BitmapRenderer.cpp` also keeps the linear projection in double
precision and removes only the round-off-sized components at cardinal angles.
This makes exact vertical and diagonal hard-stop samples agree with Chromium;
it does not change the strip's height.

## Regression and scope

`tests/suites/1497-wrapped-inline-gradient-strip-height.cpp` contains one
`TEST`, covering real and generated vertical ramps, the 45deg carried ramp,
and exact 315deg stop samples. The existing Phase 1153, generated-picture and
real-inline URL-picture suites pass with it.

The real-inline element's `url()` picture work and the engine-wide
`repeating-linear-gradient` issue remain separate; neither is included here.

## Validation

- `make -j2 test`: all 1,287 engine suites passed; the cross-origin suite ran
  114 checks with 0 failures.
- `make -j1 conformance js-conformance dom-conformance url-conformance wpt`:
  passed. HTML tree construction was 1,973/1,973; the DOM, JavaScript and URL
  targets passed, and WPT had no failure outside its listed expectations.
- `make -j1 xml-conformance diff-trees diff-xml`: XML conformance was
  1,718/1,718; all four tree-diff runs had 0 differences; XML differential
  testing had 3,958 agreements and 0 differences, and XML round trip had
  3,000/3,000. The `diff-xml` run used an `lxml` installation in a temporary
  virtual environment because the sandbox's Python is externally managed.
- `python3 tools/ci/check_docs.py --base origin/main`,
  `python3 tools/ci/check_suites.py`, and `make check-numbers`: passed.
- The focused command `make -j2 asan-suite SUITE=wrapped_inline_gradient_strip_height`
  was attempted repeatedly, but the sandbox killed `cc1plus` while compiling
  the generated `DomHtmlBindings.cpp`/`DomStyleBindings.cpp` objects. It did
  not produce a passing sanitizer result; the sanitizer and fuzz jobs remain
  for CI rather than being claimed as locally verified.
