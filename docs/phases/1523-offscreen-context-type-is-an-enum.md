# Phase 1523: OffscreenCanvas context types are an enum

`OffscreenCanvas.getContext` treated its first argument as the same
case-insensitive string as `HTMLCanvasElement.getContext`. Unknown values
returned null, `2D` returned a 2D context, and `experimental-webgl` was an
alias. Chromium instead converts the required argument to the case-sensitive
`OffscreenRenderingContextType` enum and throws `TypeError` for values outside
it, even when a context is already selected.

The OffscreenCanvas binding now converts once, validates `2d`, `webgl`,
`webgl2`, `bitmaprenderer` and `webgpu`, and rejects other values before
checking the selected context. `bitmaprenderer` and `webgpu` are valid but
unsupported here and return null without locking the canvas. Conversion
exceptions propagate; the HTML canvas string path is untouched.

## Verification

`WATCH_STATE=/tmp/1523-watch TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1523-offscreen-context-enum`,
with main's binary in `/tmp/1523-watch/pm/litebird`, compares 29 readings
against Chromium 158: 14 mended, 0 lost, 2 left. The two left are the
unimplemented bitmaprenderer and WebGPU contexts, for which Chromium returns
objects and this engine returns null.

`make -j2 suite SUITE=tests/suites/1523-offscreen-context-type-is-an-enum.cpp`
passes the missing, invalid, uppercase, whitespace, Symbol and conversion-error
cases; conversion side effects; selected-context behavior; HTML canvas controls;
and classic and module worker controls.

## Still open

This phase does not implement bitmaprenderer (already tracked in the canvas
interface task) or WebGPU (a roadmap non-goal). It does not alter HTML canvas's
own context-type handling.

The full local run passed: `make -j2 test` (1,307 suites and 114 cross-origin
checks), render conformance, HTML, JS, DOM, URL, XML and WPT conformance,
tree and XML differentials, and serial `make -j1 fuzz`. WPT reported
12,087/12,630 with no unlisted failures. The targeted sanitizer suite passed
with `make -j1 asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384' SUITE=tests/suites/1523-offscreen-context-type-is-an-enum.cpp`;
the compiler parameters keep the test-runner build within sandbox memory.

The initial CI run exposed a stale media/WebGL conformance case that expected
unknown context identifiers on both kinds of canvas to return null. The case
now distinguishes the HTML canvas's null from OffscreenCanvas's TypeError;
`make -j2 verify-media-webgl-codecs` passes 25/25 cases and 58/58 demux checks.
