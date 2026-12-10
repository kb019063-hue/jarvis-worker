# Phase 1037: canvas gradients have their interface

## What was wrong

DOM HTML/offscreen gradient factories returned plain objects, with a captured
`addColorStop` closure on every object. `CanvasGradient` was not defined in
Window or workers. A borrowed method changed its original gradient instead
of the receiver, and invalid offsets, missing arguments and invalid colours
were silently accepted. This is the CanvasGradient slice of task 1009 and
Roadmap Wave 1 Canvas 2D completion; the rest of task 1009 remains open.

## What changed

The DOM binding exposes a realm-local, nonconstructible `CanvasGradient`
interface with one writable/enumerable/configurable prototype `addColorStop`.
HTML and offscreen linear, radial and conic factory results are upgraded in
place to that prototype, removing the captured own closure but retaining the
existing native paint payload. The factory conversion and renderer paths are
not rewritten. `fillStyle`, `strokeStyle` and save/restore keep object identity.
The method checks the actual native receiver, converts its required finite
double and DOMString arguments in order, checks the offset in double precision,
parses the colour and only then appends the stop. `currentColor` resolves to
black, as required for a gradient rather than an element's computed colour.
Worker globals and `self` expose the same realm's interface.

Only the three JS binding files change; no Canvas2D renderer, compositing,
shaping, general language, CanvasPattern or context-prototype migration.
The older native `CanvasGradient::to_js_value` helper stays as it was for
non-DOM clients; DOM factories wrap its results, with the original factory
stored as a collector-visible function capture.

## Verification

Main `ac71d0ad` is genuinely red at `typeof CanvasGradient === 'function'`
(`build/1037-red.log`), after the suite compiles. The native suite covers all
six HTML/offscreen factories, interface/method descriptors, illegal and
inherited receivers, borrowing across gradients/realms, conversion order,
error nonmutation, style identity, actual paint payloads, mutable prototypes,
collection of discarded gradients and release of a context while paint stays
alive, plus classic/module workers and non-Window globals.

```sh
make -j2 suite SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp
# Only after a push, alone:
make -j2 asan-suite SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp
PYTHONPATH=build/1037-python-deps python3 tests/canvas/check_1037.py --main build/1037-main --candidate build/litebird
# Alone, interleaved with a copied-main control:
python3 tests/canvas/cost_1037.py --main build/1037-main --candidate build/litebird
```

The independent fixture asks the browser, main and candidate about interface
shape, every factory, receiver and conversion errors, borrowing, style
identity and raw pixel values. A second fixture paints interface outcomes
and real opaque linear/radial/conic gradients into actual PNGs, independently
decoded by Pillow. Existing interpolated-pixel answers must stay unchanged;
any pre-existing browser differences are reported, not hidden.

Native green passes on production source `248233b5`. The independent trial
against main `ac71d0ad` and Chromium `158.0.8127.0` asks 427 questions:
129→376 correct, **247 mended, zero LOST**. All 48 raw interpolated-pixel
answers are unchanged from main (all still differ from Chromium). Of the
379 interface/argument/identity questions, 376 match; exactly three existing
offscreen restored-style identity answers remain wrong. The trial pins their
exact names and main parity rather than allowing arbitrary mismatches.

The real PNG trial improves **9/180→171/180**, 162 mended, zero LOST. The
remaining nine samples are one visibly red offscreen restored-identity cell.
The full 800×600 browser/candidate images agree except exactly its 1600
unchanged red pixels; all three actual opaque-gradient paint controls agree.
Both HTML and offscreen raw interpolated questions record the existing
pixel-centre/interpolation gap. Native offscreen painting does restore the
gradient despite its stale property read. These are pre-existing, not new
gradient changes.
The latter is separately queued in
[task 1037](../tasks/1037-an-offscreen-context-reads-the-wrong-paint-after-restore.md).

Reference WebIDL: WPT `interfaces/html.idl` blob
`fa2daa3b778e321e97e49b1e145a44ab3e13f087` declares an opaque
Window/Worker-exposed `CanvasGradient` with `undefined addColorStop(double
 offset, DOMString color)` and no constructor.

## Isolated costs

Production source `248233b5`, measurement harness `6db5c5e9`. Nine measured
interleaved rounds after a warmup, alone, with an SHA256-identical copied-main
control; GC between short allocating batches. Checksums must exactly prove
80000 gradient creations and 1280000 lookup predicate results respectively.
Times include process startup and GC (`build/1037-cost-final.log`).

| Workload | Main median | Main-copy median | Candidate median | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 80000 gradient creations + two stops + paint identity each | 0.213847 s | 0.207534 s | 0.211069 s | −1.30% |
| 1920000 method lookups on an existing gradient | 0.392852 s | 0.388952 s | 0.416392 s | +5.99% |

All RSS medians are 34248 KiB. Main-copy drift is −2.95%/−0.99%.
The creation difference is inside the control's variation, not a speedup.
The lookup slowdown is the small real cost of an inherited method instead
of an own closure (about 12 ns per read here). No optimization is claimed.
An initial shorter calibration is in `1037-cost.log`; the longer final run
above supersedes it and had the machine to itself.

## Remaining gates

Canonical `make -j2 asan-suite
SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp` passed after
the push, alone, with no ASan/UBSan report (`build/1037-asan-suite.log`). The
canonical command disables LSan; explicit weak-context and heap-cell tests
supply the focused lifetime assertions. Production source remains `248233b5`.
Broad, strict regression and exclusive fuzz results are still in progress.
Not ready for landing.
