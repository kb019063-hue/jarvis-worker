# Finding 1154: path boundaries kept a captured context

## What was wrong

The renderer's standalone bridge installed own `beginPath` and `closePath`
closures on every DOM 2D context. Both interfaces' prototypes lacked them;
contexts did not share operation identity and a borrowed method acted on its
captured context, accepting unbranded receivers. This is the bounded path
boundary slice of ROADMAP Wave 1, Canvas 2D completion, not a path renderer fix.

## What changed

Phase 1154 installs two zero-length shared operations on each branded context
prototype. Each checks the actual receiver's native context and the interface's
own owner slot, then calls exactly the existing `begin_path` or `close_path`.
Extra arguments are ignored without conversion. DOM association removes the
two legacy closures. The standalone renderer bridge remains unchanged.

## Verification

The suite `tests/suites/1154-both-contexts-bound-paths.cpp` fails on unchanged
main at its first shared-method assertion and passes with the change. The
independent browser/main/candidate command is:

```
PYTHONPATH=build/python python3 tests/canvas/check_1154.py \
  --main build/1154/pm/litebird --candidate build/litebird
```

Against baseline `e93bf3d` and Chromium 158, source `99288e6` mends **92 of
143 readings, LOST 0, remaining wrong 0**, with all 30 native path/state/raster
readings unchanged. Five historical answer pages and five historical PNGs are
unchanged. The actual own PNG agrees in all 480,000 pixels, mending 32,000
with zero lost; the 320×20 native path/stroke band is byte-identical.

## Still open — do not mistake the control for no-loss

The explicit removed-frame page has **19 readings, 3 mended, 3 LOST**.
Saved realm-owned boundary operations stop at `make_function`'s dead-realm
check, just as the already-shared `measureText` does on unchanged main in
both interfaces. In Chromium those operations remain usable. This is the
existing realm-shutdown root tracked by task 1111 and previously classified
for Phase 1139; **the three new losses require their own landing-session
classification and written record before landing**, or a return. No workaround
bypasses or hides the guard. The phase contains the measured table.

All other context operations, native path geometry and stroking, dash
conversion, save/restore/reset, canvas state mirrors and broader interface
work remain open and unchanged.
