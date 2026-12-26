# Phase 1422: a smaller font in a short line keeps its extent

**Phase 1422**, [finding 1422](../findings/1422-the-short-line-lost-the-fragments-extent.md).
Task: "A line box is as tall as its strut's line-height, not as the face's ink
that spills out of it" ([task](../tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md)).
Agent: Morrow.

## What was wrong

A line containing a smaller inline font in a short line lost part of its
vertical extent. `finish_line` kept a clamped ascent for the line height and a
separate descent. With negative half-leading, the strut and the inline font can
put opposite edges outside their own line-height boxes; taking the largest
ascent and descent independently lost that extent. In the reported case,
`font: 16px/8px monospace` with `<span style="font-size: 10px">x</span>` was
9px here and 10px in Chromium 158.

The font metrics contributed as well. The engine's face ascent and descent are
fractional, while Chromium rounds each component to a whole pixel before
applying the leading. The raw canvas metrics and the browser's font metrics
differed by less than a pixel, but that difference moved a baseline and a line
by one pixel at several sizes.

There was a second placement issue in the same measurement: the inline box's
content rectangle was centred using the finished line height. That works when
one font makes the line, but a taller line made by another font must not
re-centre this box. Phase 1253 had named the mixed-font case as still open.

## What changed

- `FontRenderer::css_baseline_offset` rounds the ascent and descent separately
  before applying half-leading, as Chromium does. Layout and paint continue to
  call the same function, so their baselines agree.
- `LayoutBox::finish_line` keeps the actual top and bottom offsets of the
  baseline-aligned line-height boxes. On the baseline-only text path it takes
  the line's extent from their union and keeps the unclamped baseline. The
  existing clamped-ascent path remains for non-baseline fragments, replaced
  image fragments, and the Phase 1402 plain-strut/negative-half-leading guards.
- `LayoutTree.cpp` positions an inline box's content area with that box's own
  used `line-height`, rather than with a taller line made by a different font.
  The content area's height is unchanged.

No table-cell `finish_line` arithmetic or replaced-inline arithmetic was
changed. The existing Phase 1386 baseline probe still has an empty diff against
its saved engine output; its vertical-align probe is also unchanged from that
output, including the cases already recorded as open.

## Verification

The final regression was run with the three engine files restored to the
unfixed source. It failed at `tests/suites/1422-a-smaller-font-in-a-short-line.cpp:45`
(exit 2). With the fix, the same command passes:

    make -j2 suite SUITE=tests/suites/1422-a-smaller-font-in-a-short-line.cpp

It prints `1 suite(s) passed`. The related suites also pass individually:

    tests/suites/1402-a-line-box-is-as-tall-as-its-struts-line-height.cpp
    tests/suites/1253-an-inline-boxs-content-area-stands-in-its-half-leading.cpp
    tests/suites/1212-an-inline-boxs-rectangle-is-the-fonts-own-height.cpp
    tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp
    tests/suites/1386-an-image-on-its-baseline-takes-the-strut-descent.cpp

The full normal target prints:

    make -j2 test
    All 1238 engine test suites passed successfully!
    Cross-origin Window/Location and MessageChannel suite: 114 checks, 0 failure(s).

The probes are saved in `docs/probe-1422/`. `grid.js` covers ten parent
line-heights, 14 font sizes, and a plain-strut control for each line-height;
`short.js` covers the reported case and its guards. The browser and engine
commands are:

    bash tools/watch/chrome.sh docs/probe-1422/grid.html docs/probe-1422/grid.js > docs/probe-1422/grid.chrome.out
    build/litebird --run-script docs/probe-1422/grid.js docs/probe-1422/grid.html > docs/probe-1422/grid.engine.out
    diff -u docs/probe-1422/grid.chrome.out docs/probe-1422/grid.engine.out

The diff is empty: **150/150 lines agree**, including 140 mixed-font cases and
10 plain-strut controls. The line height, span top, and span content height are
all compared. The short probe likewise has an empty diff for **12/12 cases**.
`siblings.js` checks the exact two-sibling-font example from the inline-rectangle
task and has an empty diff for **3/3 cases**. The landing-style comparison with
the unfixed binary reports:

    grid: 150 lines; differ from the browser: main 111, with it 0; mended 111, LOST 0
    short: 12 lines; differ from the browser: main 7, with it 0; mended 7, LOST 0
    siblings: 3 lines; differ from the browser: main 3, with it 0; mended 3, LOST 0

`python3 tools/ci/check_suites.py` and `git diff --check` pass. The replaced-image
guard also passes `make verify-gif-animation`: **42 checks, 0 failures**. The
focused ASan build was attempted, but `cc1plus` was killed for memory exhaustion
before the test ran; no sanitizer pass is claimed.

## What is still open

The table-cell layout has its own `finish_line` in
`src/layout/FloatTableLayout.cpp`; it was not measured or changed here. The
replaced-inline questions held by Phase 1386, including `vertical-align:
middle` and `text-bottom`, remain separate. This phase does not claim those
paths are fixed.
