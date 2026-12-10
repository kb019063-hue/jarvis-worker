# Phase 1019: a measured text has the TextMetrics interface

## What was wrong

DOM canvas `measureText()` returned a plain object with twelve writable own
numbers. `TextMetrics` was undefined, `instanceof TextMetrics` threw, getters
could not be borrowed, and a measurement could be overwritten. This is the
TextMetrics portion of task 1009, not the whole canvas-interface migration.

## What changed

The DOM binding wraps the existing renderer's measurement in a numeric-only
`TextMetricsState`. Each call returns a fresh object with its realm's
`TextMetrics.prototype`, twelve enumerable/configurable getter-only
attributes and receiver branding. The exposed interface is nonconstructible.
The same result is returned by HTML and offscreen contexts, including
non-Window interpreters and classic/module workers (bare globals and `self`).
Snapshot values own neither context nor canvas, and survive later context
changes or collection. Own-property shadowing remains possible, as for an
ordinary WebIDL readonly prototype attribute. The implementation changes only
three JS binding files: no renderer, font, shaping or general language edit.
Measurement and text conversion follow the existing renderer binding exactly.
The existing missing-argument behavior of that method is not changed here.

All twelve existing numeric results are retained, including `emHeightAscent`
and `emHeightDescent`. Chromium 158 does not expose those two; removing them
would discard existing measurements. WPT's `interfaces/html.idl`, blob
`fa2daa3b778e321e97e49b1e145a44ab3e13f087`, declares all twelve readonly
attributes in this order and exposes TextMetrics in Window and Worker.
The prototype therefore has thirteen own string names, versus Chromium's
eleven. The independent trial checks that these are *exactly* the two extra
names, not arbitrary ungraded members.

## Verification

Work in progress; the native red is recorded against main `4e7f0229`:
`typeof TextMetrics` fails the first assertion. The candidate focused suite
passes, covering all twelve values against the same renderer/context,
readonly assignment, getter descriptors/names/lengths, illegal receivers,
snapshots, own-property shadowing, live realms, real classic/module workers,
collection of discarded snapshots and release of the original context while
a snapshot remains reachable.

```sh
make -j2 suite SUITE=tests/suites/1019-a-measured-text-has-the-textmetrics-interface.cpp
# After a push, alone:
make -j2 asan-suite SUITE=tests/suites/1019-a-measured-text-has-the-textmetrics-interface.cpp
python3 -m pip install --target build/1019-python-deps Pillow==12.0.0 lxml==6.0.2
PYTHONPATH=build/1019-python-deps python3 tests/canvas/check_1019.py --main build/1019-main --candidate build/litebird
# Alone, with an identical copied-main control:
python3 tests/canvas/cost_1019.py --main build/1019-main --candidate build/litebird
```

Initial independent Chromium 158 trial: 610 script answers, main 182 correct,
candidate 406 correct, 224 mended, zero LOST. All 360 numeric answers remain
identical to main; 202 still differ from Chromium (platform/font/measurement
behavior not changed here). All 248 shared interface/snapshot answers match;
the other two prototype-name answers differ only by the retained em-height
attributes. Real PNG samples improve 36/180 to 180/180, 144 mended, zero LOST;
the entire candidate PNG equals Chromium. The PNGs are decoded by Pillow,
not inferred from `getImageData` or a paint dump. The existing generic browser
screenshot driver of Phase 1001 is reused without edits.

Logs use `build/1019-`: `red.log`, `green.log`, `independent.log`, `trial/`,
`cost.log`. Final commit-pinned acceptance and full broad/sanitizer/pixel/fuzz
results will be recorded before ready. Timing includes a deliberately
read-heavy upper bound as well as creation plus ordinary reads; getter costs
are reported rather than hidden by the faster snapshot allocation path.

## Still open

The rest of task 1009: context/Path2D/gradient/pattern members and interfaces,
HTML/offscreen canvas gaps, and the unrelated event/worker interfaces. This
does not change existing numeric font-metric discrepancies, add experimental
extended TextMetrics methods, or migrate context `measureText` itself onto a
context prototype. Only the TextMetrics snapshot interface is addressed.
