# Phase 1068 (WIP): CanvasPattern objects have their interface

## What was wrong

Roadmap Wave 1's Canvas 2D completion still exposed pattern factory results as
plain objects, with a captured own `setTransform` closure. `CanvasPattern` was
undefined. There was no shared prototype method or actual-receiver checking,
and the old nonstandard six-number method did not accept DOMMatrix2DInit.
Baseline is `f5b9dbd3c415947c50e886871badd756f3a47916`.

## Current implementation, not yet accepted

Source `fdf1dde` installs the nonconstructible realm-local interface,
prototype/tag/method descriptors, intrinsic nonserializable host state, and a
shared receiver-checked method using the existing native pattern payload.
Window, documentless globals and classic/module-worker `self` expose it.
Matrix dictionaries read/convert members in WebIDL order, validate aliases,
and commit only after conversion. Unrestricted doubles saturate at the float
renderer boundary. Source/repetition conversion and renderer code are unchanged.

The initial native regression genuinely failed on the missing constructor,
then passed. Expanded native coverage includes shape/brands, all repetitions,
read/conversion ordering, exceptions/atomicity, dictionary aliases, scalar
limits, native pixels, HTML/offscreen saved-paint identity, clone/transfer
refusal, GC ownership/release and actual classic/module-worker exposure.
Five historical native sampling suites now pass the same six matrix components
through DOMMatrix2DInit rather than the old nonstandard overload; every
sampling assertion is unchanged. The full normal run passes **979 suites plus
114 cross-origin checks** (`build/1068-test.log`).

## Blocking independent pixel trial

The first 188-line Chromium/main/candidate probe scored **107 mended, zero
LOST** after rejecting a nonfinite no-op implementation (six LOST) and a raw
infinity narrowing implementation (six LOST). That result was insufficient:
its pixel rows were joined into strings, so main could have an incorrect row
but still get individual pixels right.

The committed `1068-matrix-pixels` page asks those pixels independently:
**1531 lines; main 690 wrong, candidate 264 wrong; 462 mended, 36 LOST** on
source `fdf1dde`. Twelve losses are shear `{c:1}` boundaries, and 24 are
negative-infinite `a`/`m11` sampling, each repeated under three starting states.
**This blocks readiness. No losses are waived or removed from the fixture.**
`build/1068-perpixel.log` records the full comparison. Resolve the sampling /
float-boundary interaction or find a bounded implementation which loses none;
do not call the interface complete merely because native tests pass.

Reproduce after building the named main binary as `build/1068-main`:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1068-canvas-patterns-have-their-interface.cpp
mkdir -p build/1068-watch/pm build/1068-perpixel
ln -sf "$PWD/build/1068-main" build/1068-watch/pm/litebird
cp tests/canvas/1068-matrix-pixels.html build/1068-perpixel/probe.html
cp tests/canvas/1068-matrix-pixels.js build/1068-perpixel/probe.js
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1068-watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/1068-perpixel/probe
```

## Still to do before ready

- Resolve all 36 LOST pixels and broaden the independent controls further.
- Actual PNG generator/checker, old gradient/clone/restore/interface controls.
- Canonical focused own-suite sanitizer after push. The first compile was
  deliberately stopped before completion; **no sanitizer success is claimed**.
- All eight broad gates, strict surrounding pixels, surrounding jsdom controls,
  exclusive seven-lane fuzz and isolated main/copy/candidate costs.
- Rewrite the task to what remains, update the roadmap, run document/suite/
  number checks, final green CI and landing-session handoff.

Factory argument behavior, missing offscreen `createPattern`, general context
interfaces, ordinary mirror/setter bugs and the other interface task members
remain outside this bounded slice. Only a landing session merges.
