# Phase 1319 — Canvas `lineWidth` uses ECMAScript ToNumber

Task: Offscreen restore leaves stale colour, width and composite mirrors, the
direct-assignment `lineWidth` readback slice
([task](../tasks/1043-offscreen-colour-mirrors-remain-stale.md)); finding 1319,
agent Glimmerfinch.

## What was wrong

Direct `lineWidth` assignment used the lenient host conversion
`JsValue::to_number()` rather than ECMAScript ToNumber. A numeric string could
set the renderer width while the own mirror kept a string; a boolean could
remain a boolean. Object conversion hooks were skipped, and converting a
`Symbol` did not produce the expected TypeError. Lenient prefix parsing also
accepted malformed numeric strings such as `'3px'` rather than rejecting them
with ToNumber's invalid result.

The shared property path also let an own author-defined `lineWidth` shadow
change the native context width. That write belongs to the author's ordinary
property, not the Canvas attribute.

## What changed

The Canvas `lineWidth` path calls `js_to_number()` exactly once before changing
native state. ECMAScript ToPrimitive effects and exceptions therefore happen
in order and propagate. Nonfinite or nonpositive results are ignored without
changing either the native width or its mirror. A valid positive result is
clamped to the renderer's finite `float` range, narrowed once, stored in the
context, and mirrored as the accepted native width with JavaScript number type.

A small `JsExotic` query identifies explicitly defined own author properties.
The HTML and Offscreen paint-mirror exotics use it for tracked author
`lineWidth` properties, allowing ordinary property assignment to handle the
write without calling the native setter. Offscreen save/restore retains the
numeric width behavior from Phase 1287 and now also reconciles a native zero
created by float underflow. The HTML and Offscreen contexts share the same
assignment path. Colour serialization and broader interface/prototype behavior
are unchanged.

## Verification

The unchanged-main comparison binary was built from `85b18812e`; the candidate
was `build/litebird`.

- `make -j2 all`: completed successfully.
- `make -j2 suite SUITE=tests/suites/1319-canvas-linewidth-conversion.cpp`:
  **one suite passed**. It checks ToNumber side effects and errors, invalid
  values, float overflow/underflow, native stroke geometry, own data/accessor
  shadows, HTML and Offscreen contexts, reentrant conversion, and restore.
- `python3 tools/ci/check_suites.py`: passed; **770 suite files**, 377 suites
  in `tests/test_suite.cpp`, and no suite-format errors.
- `TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1319-offscreen-linewidth-conversion`:
  **21 readings; unchanged main differed from Chromium on 20, the candidate on
  0; 20 mended, LOST 0**.
- `TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1287-offscreen-width`:
  **590 readings; main differed on 62, candidate on 0; 62 mended, LOST 0**.
- `TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1043-restored-paint`:
  **369 readings; main and candidate both had 0 browser differences; LOST 0**.
- `make -j2 -l1 asan-suite SUITE=tests/suites/1319-canvas-linewidth-conversion.cpp`:
  **one suite passed under ASan and UBSan**. The first unrestricted two-job
  build was killed for memory while compiling `DomStyleBindings.cpp`; rerunning
  the same focused target with the load limit passed.
- `make -j2 test`: **all 1,160 engine suites and 114 cross-origin checks
  passed**, including the conversion-exception and native-width controls above.
- `python3 tools/ci/check_docs.py --base origin/main`: **0 failures**.
- With `lxml` on `PYTHONPATH`, `make -j2 test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml`:
  passed. It ran **1,160 engine suites and 114 cross-origin checks**; HTML
  tree construction **1,973/1,973**, DOM **678/678** plus **68/68** everyday
  probes, URL **1,188/1,188**, and W3C XML **1,718/1,718**. JavaScript
  conformance was **1,154/1,158** with its four counted failures and **90/90**
  everyday probes. WPT was **9,570/9,824**, with **254 listed failures and 0
  unlisted**. `diff-trees` passed its 1,500-page lanes. The differential XML
  check reported **4,000 documents, 0 DIFFER**, and **3,000/3,000** round trips.
- `make -j1 fuzz`: **0 findings** in 400 parser mutations, 400 pipeline runs,
  1,927 XML documents plus 600 mutations, 2,400 media cases, 5,009 CSS color
  inputs, and the Brotli/network mutation suites; all **4/4** planted network
  faults were caught.

## Still open

Wide-gamut paint and `currentColor` serialization, and broader Canvas
interface/property-shape and prototype semantics. This phase repairs only the
direct `lineWidth` assignment/readback path and its established Offscreen
save/restore mirror.
