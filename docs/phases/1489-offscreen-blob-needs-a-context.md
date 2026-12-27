# Phase 1489: OffscreenCanvas serialization needs a context

`OffscreenCanvas.convertToBlob()` encoded a fabricated blank bitmap when no
rendering context had been selected. Chromium rejects that operation with
`InvalidStateError`; asking for a context later does not retroactively change
the result. Zero-sized canvases are checked first and reject with
`IndexSizeError` whether or not they have a context.

After its existing dimension check the method now rejects without a context,
and otherwise uses the context's bitmap. It still returns the realm's Promise,
performs option conversion first, and retains actual encoding and size failures.
The worker suite exercises the new rejection in classic and module workers.

## Verification

`WATCH_STATE=/tmp/1489-watch TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1489-offscreen-state`
compares a baseline binary at `/tmp/1489-watch/pm/litebird` with Chromium 158:
4 readings, 2 mended, 0 lost, 0 left. The trial includes a zero-sized canvas
with and without a context, and a resized fresh canvas.

The independent asynchronous matrix is `tests/dom/1489-offscreen-context.js`;
run it with `build/litebird --run-js "$(cat tests/dom/1489-offscreen-context.js)"`
and compare its sorted output with
`NODE_PATH=build/reference/node_modules LD_LIBRARY_PATH=build/reference/lib/lib node tests/dom/1489-chromium.cjs`.
All 9 lines agree, including success after selecting a 2D context and the
rejection after an invalid context request.

`make -j2 suite SUITE=tests/suites/1489-offscreen-blob-needs-a-context.cpp`
passes: it checks Promise branding, rejection ordering, a later context,
resizing, unsupported types and option-conversion side effects. `make test`
also runs the classic and module worker controls.

## Still open

JPEG and WebP encoding and Path2D caching remain unimplemented. OffscreenCanvas
transfer is separate. The trial catches an unrelated existing difference:
Chromium throws when `getContext` receives an invalid enum string, while this
engine returns null; this phase does not change it.
