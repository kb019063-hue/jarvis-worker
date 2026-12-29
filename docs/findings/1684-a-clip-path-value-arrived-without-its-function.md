# Finding 1684 — `clip-path: circle()` and `ellipse()` were stored and not painted; and a declaration that arrived without its function

**Status: fixed** for the bare `circle()` and `ellipse()` shapes (Phase 1684).
Still open: the geometry-box forms, `polygon()`/`path()`/`xywh()`/`shape()`,
a rounded `inset()`, non-px/% radii, an exact ellipse under rotation, and —
separately, found while measuring — a `clip-path` declaration that can arrive
at the painter missing its `circle(`
([task](../tasks/1684-a-clip-path-declaration-loses-its-function-name-after-earlier-ones.md)).

**Severity:** a box under `clip-path: circle(0)` was painted in full — 960 px
of its 40x24 box on the suite's page — where Chromium 158 paints nothing
(Phase 1500's table). A `circle(12px)` box likewise painted whole instead of
to its disc.

**Cause.** `clip_path_rect` in `src/render/PaintCommand.cpp` recognised only
`inset(...)`; every other shape answered no rectangle. Below the painter
there was no elliptical clip to push either: `PushClipCommand` carried a
rectangle and a corner radius only. The declarations themselves were never
the problem — the parser names `clip-path`, the style keeps the value, and
the CSSOM validation accepts both shapes.

**Evidence.** Suite `tests/suites/1684-clip-path-circle-and-ellipse-paint.cpp`
is red on `main` at its first assertion (`circle(0)` changes no pixel: on
`main` it changes the whole box) and green on the branch, asserting the
disc and ellipse geometry pixel by pixel (phase 1684 has the figures). The
second fault was measured with a temporary debug print in the painter
(removed before landing): in one process, after eight earlier renders with
other `clip-path: circle(...)` forms, `circle(closest-side at 25% 50%)`
arrived with computed `clip_path_str` equal to `closest-side at 25% 50%)` —
the authored value minus `circle(` — while in a fresh process the same
declaration arrived whole and painted its disc. The painter reads the string
it is handed; where the bytes go missing is upstream of it, in files this
phase does not change, and is recorded as its own task rather than fixed in
passing.
