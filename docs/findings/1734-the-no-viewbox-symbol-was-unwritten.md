# Finding 1734 — The no-viewBox symbol was unwritten, not broken

- **Phase:** [1734 — A `<symbol>` with no `viewBox` takes the instance's viewport](../phases/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.md)
- **Task:** [A `<use>` instance's viewport is the percentage basis inside it](../tasks/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md)
- **Date:** 2026-12-31

## Root cause

Phase 1703's task file recorded a remaining gap: a `<use>` instance whose
viewport is a `<symbol>` with no `viewBox`, which takes the instance's
`width`/`height` as its user space. It said the arrangement was "unwritten
rather than unknown", and that the painter already treated it the way the
rule says.

Checking `src/render/SvgRenderer.cpp`'s `"use"` branch confirmed that:
`sym_ref_w`/`sym_ref_h` start from the `<use>`'s `width`/`height` (resolved in
the enclosing viewport, or `ref_w`/`ref_h` by default), and a symbol's
`viewBox` replaces them only when present and valid. Phase 1703's suite had
only exercised a symbol *with* a `viewBox`, so the branch without one had no
pixel-level assertion.

## Resolution

A new suite measures five no-viewBox arrangements — a 20×20 instance, a
40×40 instance, an inherited `50%`, percentage `width`/`height` on the `<use>`,
and the attribute path as a pixel-for-pixel control — separating the
instance's basis from the root's by pixels only one of them paints. All pass
with **no engine change**. The finding is a coverage gap, not an observed
implementation defect; the row's open clause is now written and graded.
