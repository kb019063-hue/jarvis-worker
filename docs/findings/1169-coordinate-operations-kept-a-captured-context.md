# Finding 1169: coordinate operations kept a captured context

## What was wrong

The renderer's per-context bridge exposed `moveTo` and `lineTo` as own captured
closures. Neither context prototype had the operations. Borrowing targeted the
captured context, accepted unrelated receivers, and did not apply WebIDL's
ordered numeric conversion. Missing arguments were ignored; `undefined` was
read as zero rather than NaN; object/array and symbol conversion did not follow
JavaScript ToNumber. This is the bounded coordinate-operation slice of ROADMAP
Wave 1 Canvas 2D completion, not a geometry/precision/raster change.

## What changed

Phase 1169 puts shared length-two nonconstructible operations on both branded
context prototypes. They validate the actual receiver, require two arguments,
convert x and y left-to-right using ToNumber, then invoke the unchanged native
move/line method with the same float storage. CanvasPath's coordinates are
unrestricted doubles: both are converted before the native operation ignores
non-finites. Extra arguments are not converted. DOM association removes only
the corresponding two own legacy closures; the standalone bridge is unchanged.

## Verification

```
make -j2 suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp
PYTHONPATH=build/python python3 tests/canvas/check_1169.py \
  --main build/1169/pm/litebird --candidate build/litebird
```

On baseline `b6d455b` against Chromium 158, source `68fd1d6` fixes **156 of
269 readings, zero LOST, zero remaining wrong**. The suite is red on unchanged
main at its first shared-operation assertion and green with this source. The
phase records full normal, pixel, cost and focused sanitizer acceptance as it
completes, with exact commands and measured trees.

## Still open — explicit lifecycle losses

The separate removed-frame page has **17 readings, 7 mended, 3 LOST**. Two
are saved offscreen coordinate operations stopping at the existing shared
`make_function` dead-realm guard; saved `measureText` shows that fault on
unchanged main in both interfaces. The third is live-local HTML drawing after
frame removal: the new prototype door acts on a retained native context where
Chromium no longer records geometry. Main already shows that fault through
saved own move/line calls (its probes true where Chromium's are false).

These are **two mechanisms**, not three instances of the same guard. Lander
must classify and record the newly exposed cases, or return the PR, before
landing. Previous Phase 1139/1154 decisions are evidence, not permission for
this head. No guard workaround or native-state change hides the cases.
Native precision/geometry/raster, other coordinate operations and Path2D's
separate bindings, save/restore/reset and the broader interface task remain
open and unchanged.
