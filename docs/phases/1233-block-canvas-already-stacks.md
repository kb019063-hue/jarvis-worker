# Phase 1233: Block canvases already stack

Phase 1117's screenshot on `04a9c9e` showed two 120×40 block canvases side by
side. That report remained open, but Phase 1006 subsequently taught the
layout tree and block formatting path that an `ImageNode` with `display:block`
is block-level. A canvas is also an `ImageNode`. No production layout change
is made here: this phase verifies the original report and pins it as a canvas
regression test.

## Measurements

Chromium 158.0.8127.0 and the current main at `d00f97393` put the canvases at
`(0,0,120,40)` and `(0,40,120,40)`. Historical `04a9c9e` put the second at
`(120,0,120,40)`. The measurement page also asks inline, inline-block, mixed
text, margins and auto-centering. Its 18 readings compare historical source,
current main and Chromium: **4 mended, 0 lost; 12 remain wrong**. Those 12
follow an existing inline replaced-element line-height difference (the inline
row is 30px high here and 34px in Chromium) and its downstream positions;
they are not claimed as fixed. The original canvas pair and its parent match.

```sh
# With main in build/litebird and the historical binary in /tmp/1233-old:
mkdir -p /tmp/1233-watch/pm
ln -sf /tmp/1233-old/build/litebird /tmp/1233-watch/pm/litebird
WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/1233-watch TRY_LOT=$PWD/build/litebird \
  bash tools/watch/try.sh tests/layout/1233-block-canvas
python3 tests/layout/check_1233.py --old /tmp/1233-old/build/litebird --current build/litebird
```

The second command needs Pillow and the Chromium installation made by
`try.sh`. It paints actual red and blue canvas bitmaps and compares all
480,000 pixels of the 800×600 PNG, not just script rectangles: historical
main differs at 9,600, current main at **0**, 9,600 pixels mended and 0 lost.
The focused `tests/suites/1233-block-canvas-placement.cpp` independently pins
both bounding rectangles, inline placement and six actual rendered pixels.

`git blame` locates block `ImageNode` normalization at `69aa3a388` and the
corresponding formatting-context check at `035cb2f6c`, both included in
[Phase 1006](1006-an-image-takes-a-margin-a-share-and-its-intrinsic-size.md),
merged as `cd819c504` after the old report. This is attribution from code and
measurements, not a claim that this PR introduced a layout fix.

Local `make -j2 -l1 test` passed 1,099 engine suites and 114 cross-origin
checks. `make conformance` passed 1,973/1,973; `js-conformance` 1,154/1,158;
`dom-conformance` 678/678; `url-conformance` 1,188/1,188;
`xml-conformance` 1,718/1,718; `wpt` 9,570/9,824 with all 254 failures
listed. `diff-trees` and `diff-xml` passed with zero unlisted differences.
`make -j2 -l1 asan-suite SUITE=tests/suites/1233-block-canvas-placement.cpp`
passed ASan/UBSan, and the seven-part `make -j1 fuzz` passed alone. Existing
Phase 1006 image and Phase 1117 canvas factory suites both passed individually.
`make render-conformance` passed its recorded floor (77/78 pages plus 41/41
body-origin pages, 45,016/45,016 canvas pixels), and `make reference-diff`
agreed on all 321 graded boxes across 36 pages.
