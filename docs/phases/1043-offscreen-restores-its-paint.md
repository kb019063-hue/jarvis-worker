# Phase 1043: an offscreen context reads its restored paint

## What was wrong

Wave 1's Canvas 2D completion includes the values scripts read back, not
only native pixels. Offscreen contexts exposed the renderer's bare
`save()`/`restore()` closures, while their own JS `fillStyle`/`strokeStyle`
properties shadowed native live reads. Restoring a saved gradient or pattern
painted correctly but returned the intervening colour. All three gradient
factories reproduced it. The native regression suite genuinely failed on
unchanged source at the first restored-object identity assertion
(`build/1043-red.log`, baseline binary from `d71ee55d`).

## What changed

Only the offscreen binding path changes. `OffscreenPaintMirrors` keeps four
mirrored values beside the native state stack. Native stack depth governs
successful pushes, the 256-frame cap and empty pops. Object paints retain
exact identity; colours serialize from the native colour without writing
through its setter. Restore writes existing ordinary engine mirror slots
directly, never reparses a colour or mutates restored native paint. Deleted
slots stay deleted. Explicit author property definitions are tracked and
left alone, including accessors and nonconfigurable data properties.

The saved mirror frames are traced through the context's host state. Both
closures capture the context object through the function payload's traced
capture mechanism, not an opaque JS ownership edge. Resizing clears the
native and mirror stacks together. No rasterizer, gradient/pattern interface,
factory conversion, compositor, general JS property operation or HTML
context synchronization implementation changes.

A first one-line reuse of the HTML synchronization helper was **rejected**:
the first 66-answer independent trial mended 16 but lost seven answers. It
made translucent paints opaque and erased author-defined own shadows. The
robust offscreen binding replaced that cut; the HTML defects are deliberately
left visible in the reference fixture and recorded as a separate
[task](../tasks/1043-html-restore-rewrites-colours-and-own-shadows.md).

## Verification

Work in progress. The focused normal suite and initial 66-answer independent
trial pass on `5c55a85` (16 mended, zero LOST). The final broader colour
cross-product, real PNG, canonical focused sanitizer, broad gates and isolated
main/copy/candidate costs are not yet complete. This phase is not ready to land
on that preliminary evidence alone.

Reproducible commands (build the named main binary before applying this patch):

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1043-offscreen-restores-its-paint.cpp
make -j2 asan-suite SUITE=tests/suites/1043-offscreen-restores-its-paint.cpp
python3 tests/canvas/check_1043.py --main build/1043-main --candidate build/litebird
python3 tests/canvas/cost_1043.py --main build/1043-main --candidate build/litebird
```

The native suite covers gradients from all three factories, patterns made by
an HTML context and used by either context type, fill and stroke identity
and pixels, nested/empty/capped stacks, same-value resize, translucent colour
state, explicit property shadows/deletions, GC-only saved object retention,
retained restore lifetime, clone-brand controls and documentless/classic/module
worker contexts. Offscreen `createPattern()`/`reset()` exposure is not added
in passing.

## Still open

The HTML helper's pre-existing alpha/shadow defects, ordinary canvas property
serialization outside this restore path, factory conversion gaps, interpolated
gradient pixel-centre differences and wider Canvas 2D completion remain open.
This phase does not claim a rasterization improvement or a speedup.
