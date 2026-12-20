# Phase 1287 — offscreen restore remembers converted widths

Task: offscreen restore leaves stale colour, width and composite mirrors,
the primitive numeric-conversion width slice
([task](../tasks/1043-offscreen-colour-mirrors-remain-stale.md)); finding 1287,
agent Arena.

## What was wrong

The offscreen save stack recorded a `lineWidth` mirror only when its own value
was a number. After `x.lineWidth = '3'; x.save(); x.lineWidth = 8; x.restore()`,
Chromium reads the number `3` and the native state here was also `3`, but the
mirror still read `8`. Boolean `true` and other accepted primitive numeric
strings had the same problem.

## What changed

`OffscreenPaintMirrors` recognizes numeric strings and booleans when saving a
width. It compares ECMAScript numeric conversion to the native float, and
records the native value only if both conversions are positive, finite and
agree. It does not convert objects or invoke script at save time, call a
setter during restore, or replace an author-defined shadow. The agreement check
matters: the existing native setter accepts `'3px'` as `3`, where numeric
conversion rejects it, and refreshing that mirror can lose an answer that
happened to match the browser. Existing numeric widths keep the same path.

## Verification

With `/tmp/watch/pm/litebird` built from the original main and
`TRY_LOT=build/litebird`:

- `tools/watch/try.sh tests/canvas/1287-offscreen-width`: Chromium 158,
  **590 readings, 143 mended, LOST 0**. This includes valid and invalid
  strings, numbers and booleans, nested and borrowed restores, direct reads,
  own data/accessor and deleted-property controls, and eight native stroke
  pixel readings after a converted width is restored.
- The same command over `tests/canvas/1209-offscreen-state`,
  `1209-offscreen-numeric`, `1209-color-precision`, `1043-restored-paint`,
  `1043-restore-controls`, `1043-receiver-edges`, `1054-html-restore`,
  `1054-html-receivers` and `1054-prototype-controls`: **3,104 readings,
  20 mended, LOST 0**. The fixed readings are in `1209-offscreen-numeric`.
- `make -j2 suite SUITE=tests/suites/1287-offscreen-numeric-width-restore.cpp`:
  one suite passed, including numeric readback, float precision, invalid-string
  coincidence, own shadows, nested and borrowed restores, and stroke geometry.
- `python3 tools/watch/1209-canvas-state-cost.py /tmp/watch/pm/litebird build/litebird`
  ran alone: 40,000 save/restore cycles, median of nine, 0.061867 seconds
  on main and 0.062913 seconds here (1.7% more).
- `make -j2 -l1 asan-suite SUITE=tests/suites/1287-offscreen-numeric-width-restore.cpp`:
  the focused suite passed under ASan and UBSan. An unrestricted first build
  stalled while two large files compiled together; it was stopped and rerun
  with the load limit.
- `make -j2 test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml`:
  passed: 1,139 engine suites and 114 cross-origin checks; WPT 9,570/9,824,
  254 listed failures and none unlisted; XML differential zero differences in
  4,000 documents and 3,000 round trips.
- `make -j1 fuzz`: passed serially without findings.

## Still open

Direct assignment readback can still be a string or boolean rather than a
number. Objects with numeric conversion are not handled by this slice; nor is
the legacy setter's permissive string grammar, which admits `'3px'`.
Wide-gamut and `currentColor` serialization and context interface/property
shape remain open. The HTML canvas path is unchanged.
