# Phase 1068 (WIP): CanvasPattern objects have their interface

## What was wrong

Roadmap Wave 1's Canvas 2D completion exposed pattern factory results as plain
objects, with a captured own `setTransform` closure. `CanvasPattern` was
undefined. There was no shared prototype method or actual-receiver checking,
and the old nonstandard six-number method did not accept DOMMatrix2DInit.
Baseline is `f5b9dbd3c415947c50e886871badd756f3a47916`.

## What changed

Engine/suite source `ad034414` installs the nonconstructible realm-local
interface, prototype/tag/method descriptors, intrinsic nonserializable host
state, and a shared receiver-checked method using the existing native pattern
payload. Window, documentless globals and classic/module-worker `self` expose
it. Matrix dictionaries read/convert members in WebIDL order, validate aliases,
and commit only after conversion. Unrestricted doubles saturate at the float
renderer boundary. Source/repetition factory behavior is unchanged.

A bounded pattern-nearest-sampling repair is necessary: wrap floating tile
coordinates before narrowing to integer texels, avoiding out-of-range casts.
A repeated axis that overflows through finite inverse coefficients stays on
its seam without discarding the other finite axis. NaN inverse matrices
produce transparent samples. Filtering, mip selection, compositing, general
matrix inversion and non-repeating edge behavior are unchanged.

The initial native regression genuinely failed on the missing constructor,
then passed. Expanded coverage includes shape/brands, all repetitions,
read/conversion ordering, exceptions/atomicity, aliases, scalar limits,
negative-infinite/overflow/NaN samples, native pixels, HTML/offscreen saved-paint
identity, clone/transfer refusal, GC ownership/release and real classic/module
worker exposure. Five historical native sampling suites now pass the same
six components through DOMMatrix2DInit rather than the nonstandard overload;
every geometry/pixel assertion is unchanged.

## The rejected cuts and the remaining tie judgment

The first 188-line probe joined pixel rows into strings. Its initial
**107 mended, zero LOST** result was insufficient: a finer committed
1531-line page found **36 LOST** individual pixels despite wrong joined rows
on main. Twenty-four were actual repeat-seam/overflow errors, now repaired.
The native suite now guards those edge samples.

The remaining **12 Chromium disagreements** are exactly equidistant
nearest-neighbour choices under shear `{c:1}`:
`matrix/{0,1,2}/10/pixel/{11,12,13,14}` in `1068-matrix-pixels.js`.
The repaired page has 582 mended, 12 LOST under strict browser grading.
**No waiver is assumed. Lander judgment is pending before readiness.**

Independent proof: `1068-nearest-twins.{html,js}` and
`check_1068_nearest.py`. For shear `[1 1 0; 0 1 0]`, exact rational inverse
coordinates at device centres are `(x-y,y+1/2)`. The first coordinate is
exactly halfway between adjacent texel centres. The Python verifier uses
Fractions, not Litebird's renderer: a tie allows only those two nearest
texels; any off-boundary lookup allows exactly one. Chromium twins displaced
by +/-1/8 texel and the candidate each pass **128 unique samples +64 exact
ties**; every unique off-boundary sample agrees exactly. This is not an error
tolerance or a waiver for arbitrary colours. Reproduce:

```sh
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1068-watch" bash tools/watch/chrome.sh tests/canvas/1068-nearest-twins.html tests/canvas/1068-nearest-twins.js > build/1068-twins.chrome
build/litebird --run-script tests/canvas/1068-nearest-twins.js tests/canvas/1068-nearest-twins.html > build/1068-twins.candidate
python3 tests/canvas/check_1068_nearest.py build/1068-twins.chrome build/1068-twins.candidate
```

## Independent scripts and real PNG

On source `ad034414`, the own script scores **73/188 main, 183/188 candidate;
110 mended, zero LOST**. The smoothing cross-product asks each pixel
independently for low/medium/high: **4591 lines, 2094 mended, zero LOST**.
The actual whole 800x600 PNG is **464640/480000 main, 480000/480000 candidate**:
15360 mended pixels, zero LOST, tolerance zero. These are pixels of one page,
not 15360 independent tests. The last two opaque control rows remain
byte-identical to main and Chromium. Reproduce:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1068-canvas-patterns-have-their-interface.cpp
python3 -m pip install --target build/1068-python-deps Pillow==12.0.0 lxml
PYTHONPATH=build/1068-python-deps python3 tests/canvas/check_1068.py --main build/1068-main --candidate build/litebird
# Copy each .html/.js fixture to an ignored trial directory, then:
mkdir -p build/1068-watch/pm
ln -sf "$PWD/build/1068-main" build/1068-watch/pm/litebird
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1068-watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/TRIAL/STEM
```

## Acceptance pending

Canonical focused own-suite sanitizer is running after push. No sanitizer
pass is claimed yet. Final full native/broad gates, old gradient/clone/restore
controls, strict surrounding PNGs, jsdom controls, exclusive seven-lane fuzz,
isolated main/copy/candidate costs and final green CI remain to be recorded.
The pre-nearest-repair full normal run passed 979 suites+114 cross-origin
checks; that is not substituted for a final-tree run.

## Still open

Other interface-task members, source/repetition factory conversions, missing
offscreen `createPattern`, singular/noninvertible sampling, non-repeating edge
sampling and general context matrix/mirror/setter semantics remain open. This
is not a general rasterization or matrix-inversion repair. The task is not
closed. Only a landing session merges; after handoff the agent waits through
active-watch feedback and handles returns without ending the turn.
