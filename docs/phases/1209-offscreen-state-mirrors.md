# Phase 1209: Offscreen restore remembers valid ordinary state

A native `OffscreenCanvasRenderingContext2D` restore already recovered its
paint and drawing state, but ordinary own mirror properties could still read
what was assigned after `save()`. Phase 1043 recovered gradient and pattern
identity; it deliberately left colours, widths and compositing modes alone
because existing invalid setters can corrupt the native fields. A blanket
mirror refresh therefore loses answers that were right by coincidence.

The existing mirror stack now records validated ordinary colour, numeric width
and compositing mirrors along with object paints. It writes an eligible
engine-owned property directly after a successful native pop: it does not
call a setter, alter native pixels, recreate deleted properties, or replace
explicit author-defined shadows. Empty pops, the bounded native stack, resize,
actual receiver and garbage collection use the established Phase 1043 path.
Only valid legacy-sRGB colours are serialized from the native colour; the
full-precision/special colour path, invalid values, and nonnumeric widths are
left alone when saved. Widths use the native float value, matching Chromium's
numeric readback. This is deliberately not general setter validation.

## Browser measurements

On base `9cdd6520d` and the candidate, compared with Chromium 158 using
`WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh`
with each stem (`/tmp/watch/pm/litebird` is the base binary):

| stem (`tests/canvas/`) | readings | mended | lost | candidate still wrong |
| --- | ---: | ---: | ---: | ---: |
| `1209-offscreen-state` | 183 | 102 | 0 | 6 |
| `1209-offscreen-numeric` | 390 | 210 | 0 | 155 |
| `1209-color-precision` | 530 | 421 | 0 | 89 |
| `1043-restored-paint` | 369 | 186 | 0 | 0 |
| `1043-restore-controls` | 385 | 2 | 0 | 62 |
| `1043-receiver-edges` | 169 | 0 | 0 | 15 |
| `1054-html-restore` | 905 | 0 | 0 | 198 |
| `1054-html-receivers` | 169 | 0 | 0 | 29 |
| `1054-prototype-controls` | 4 | 0 | 0 | 1 |

The pages ask colour/alpha and width/operation cross-products, pixel results,
invalid saved and intervening assignments, explicit own data/accessors,
deletions, nested and borrowed calls, and existing HTML/object-paint controls.
The broader numeric page initially found three losses: a string width was
mistaken for a composite operation and a wide-gamut colour was converted to
sRGB. The candidate was narrowed and the page rerun; both are regressions
covered by the focused suite. The remaining defects include invalid setter
handling, numeric-string width, wide-gamut/currentColor readback and property
shape. They are not claimed fixed.

`make -j2 -l1 test` passed 1,087 suites and 114 cross-origin checks.

After the final canonical-colour fast path, the focused ASan/UBSan suite,
`make conformance` (1,973/1,973), `js-conformance` (1,154/1,158),
`dom-conformance` (678/678), `url-conformance` (1,188/1,188),
`xml-conformance` (1,718/1,718), `wpt` (9,570/9,824; all 254 failures
listed), `diff-trees`, `diff-xml` and `fuzz` passed. The fuzz run requires
`make asan-build` after the focused sanitizer suite. The full test, focused sanitizer and fuzz passed after the fast path.

`python3 tools/watch/1209-canvas-state-cost.py /tmp/watch/pm/litebird build/litebird`
ran alone, with nine interleaved measured rounds after warmup. For 40,000
save/restore cycles on a small offscreen canvas with two canonical opaque
colours, the base median was 0.0470 s and the candidate 0.0698 s: 48% more,
about 0.57 microseconds per cycle. The first candidate, which reparsed both
colours on every save, took 0.1138 s versus 0.0494 s on its base run (130%
more). The fast path requires the string to match the native colour exactly;
it does not apply to translucent, unsupported or mismatched values.
