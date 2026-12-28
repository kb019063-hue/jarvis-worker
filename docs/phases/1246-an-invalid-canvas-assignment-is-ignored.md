# Phase 1246: an invalid canvas assignment is ignored

A canvas 2D context takes four drawing-state attributes — `fillStyle`,
`strokeStyle`, `lineWidth` and `globalCompositeOperation` — and Canvas 2D
§4.12.5.1 gives each a set of values. An assignment outside that set is not an
error: the setter ignores it and the attribute keeps what it had. This engine
did the opposite, and the renderer's own state was what got the invalid value.

- `fillStyle` and `strokeStyle` went through `Color::parse`, which cannot
  fail — it answers black for text it does not understand — so
  `x.fillStyle = 'bogus'` made the paint opaque black. The property read back
  the offending text (it is an own mirror of the string that was written),
  which hid the corruption until the next shape was drawn.
- `lineWidth` stored any number, including `0`, `-2`, `NaN` and `Infinity`.
- `globalCompositeOperation` stored any name; the pixel compositor then fell
  back to `source-over` for one it did not know, so the property and the paint
  disagreed.

The drawing state is what `save()` copies and `restore()` puts back, so the
invalid value travelled: phase 1209's mirror synchronizer, whose whole job is
to stop the own mirrors reading values the browser never had, could only
decline to copy such state — it cannot repair it. That is the first of the
three pieces the row names as still open, and the one the other two rest on.

## What changed

- `src/js/JsValue.cpp`, the canvas branch of `set_property`: each attribute
  asks first and returns handled-and-unchanged when the value is not one it
  takes, so neither the native state nor the object's own mirror is written.
  A colour string is asked of `CssColor::parse`; a width must be finite and
  greater than zero (`'7'` is converted and taken, as the IDL's double
  conversion says); a compositing name is asked of the new
  `CanvasRenderingContext2D::is_composite_operation_name`.
- `include/litebird/render/Canvas2D.hpp`, `src/render/Canvas2D.cpp`: that
  name question, the §4.12.5.1.10 list. The compositor keeps its
  `source-over` fallback for painting — it is only the attribute that refuses
  a name it does not have.

A gradient or a pattern is still a paint: an invalid colour beside it changes
nothing, and the object that was set still reads back from `fillStyle` and
`strokeStyle`.

## Browser measurements

Chromium 158 through `tools/watch/chrome.sh`, `main` (66cf073) and this head
compared with `tools/watch/try.sh`: `WATCH_SANDBOX=$PWD
TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/canvas/STEM`.

| stem (`tests/canvas/`) | lines | main wrong | with it wrong | mended | lost |
| --- | ---: | ---: | ---: | ---: | ---: |
| `1246-invalid-state` (new) | 29 | 22 | 2 | 20 | 0 |
| `1043-restored-paint` | 369 | 0 | 0 | 0 | 0 |
| `1043-restore-controls` | 385 | 62 | 62 | 0 | 0 |
| `1043-receiver-edges` | 169 | 15 | 15 | 0 | 0 |
| `1054-html-restore` | 905 | 198 | 192 | 6 | 0 |
| `1054-html-receivers` | 169 | 29 | 29 | 0 | 0 |
| `1054-prototype-controls` | 4 | 1 | 1 | 0 | 0 |
| `1209-offscreen-state` | 183 | 6 | 0 | 6 | 0 |
| `1209-offscreen-numeric` | 390 | 155 | 50 | 105 | 0 |
| `1209-color-precision` | 530 | 89 | 89 | 0 | 0 |

Nothing main had right is lost on any of the ten pages, and the width and
compositing pieces of the two `1209` pages fall with the invalid assignment
that used to corrupt them. The two readings still wrong on the new page are
the row's other open piece — `x.fillStyle = 'currentColor'` reads back the
text where the browser writes `#000000`, and `'transparent'` where it writes
`rgba(0, 0, 0, 0)` — serialization, not validity.

## How it was verified

```
make -j2 all && make -j2 test        All 1106 engine test suites passed
make suite SUITE=an_invalid_canvas_state_assignment_is_ignored   PASSED
python3 tools/ci/check_docs.py --base origin/main                0 failure(s)
python3 tools/ci/check_suites.py                                 0 failure(s)
python3 tools/ci/check_numbers.py                                0 failure(s)
```

`tests/suites/1246-an-invalid-canvas-state-assignment-is-ignored.cpp` holds
the answers this page found, on both context kinds: the readback, the pixels,
the paint object, the save/restore across an invalid assignment, and the
valid assignment after one. The `tests/canvas/` pages above are the browser
comparison anyone can rerun.

## What is still open

- The row's other pieces: the mirror a `save()` records for a width written as
  a string (`x.lineWidth = '7'`), the wide-gamut and `currentColor`
  serialization named above, and the interface/property-shape and prototype
  controls. They are in
  [the task](../tasks/1043-offscreen-colour-mirrors-remain-stale.md), whose row
  stays open.
- A canvas context's `fillStyle = null` and `= undefined`: the IDL converts
  both to the strings `"null"` and `"undefined"`, which are no colour, so they
  are ignored here as Chromium ignores them; the suite pins `null`.
