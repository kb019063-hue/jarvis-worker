# An image on its baseline takes the strut's descent

**Phase 1386** makes a plain inline picture on its line's baseline a box of the line.
Its bottom margin edge is on the baseline, so the line reaches up by the picture's
height, and the strut keeps its descent under the baseline. A 20px picture in a
`16px/20px` line is a 25px line, as in Chromium 158. Before, it was 20px: the picture
was left out of the line's ascent and descent, and the descent was lost. Finding 1386
says why.

What changed is one branch in `fragment_baseline` (`src/layout/LayoutBox.cpp`,
`layout_inline_formatting_context`): an `ImageNode` that is not block-level, on the
baseline, contributes its height. The same rule covers an `<iframe>` (an `ImageNode`
in this engine), which Chromium also gives the strut's descent. Phase 1197's suite
had `fit=>300x200` for an iframe in a block; Chromium 158 gives 204, the same as this
phase, so that one expected value was corrected to 204.

## Verification

- `docs/probe-1386/page.html` is 17 cases: a picture's margins (`margin-bottom`,
  `margin-top`, `margin: 10px 0`, a negative `margin-top`), its `vertical-align` of
  `bottom` and `top`, heights of 40px and 10px, a 10px/12px line, and six pictures in
  text, `<br>` and `width`/`height` mixes. `probe.js` prints one line per case.
- `diff docs/probe-1386/chrome.out docs/probe-1386/engine.out` is empty (Chromium 158
  and this engine give the same 17 lines).
- `make test` is exit 0 and prints `1213` `PASSED` lines, including
  `an_image_on_its_baseline_takes_the_strut_descent`
  (`tests/suites/1386-an-image-on-its-baseline-takes-the-strut-descent.cpp`, which
  is the probe page).
- Before the change (`main`'s `LayoutBox.cpp`), the same suite fails at its first
  assertion; that is the regression it holds.

## Still open

These were measured against Chromium 158 after this phase and are not fixed here:

- `vertical-align: middle` and `text-bottom` (`docs/probe-1386/va.html`): the
  engine's picture is half a pixel higher than Chromium's, and a `text-bottom` picture
  taller than its text is one pixel short. Neither takes the baseline branch, so neither changed.
- The text baseline of a `20px/24px` line is 18 in this engine and 19 in Chromium 158,
  so a picture on that line's baseline is one pixel off as well. The text baseline
  is not part of this phase.
