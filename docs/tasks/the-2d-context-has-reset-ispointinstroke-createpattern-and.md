# The 2D context has `reset`, `isPointInStroke`, `createPattern` and `createConicGradient` since Phase 280

**The 2D context has `reset`, `isPointInStroke`, `createPattern` and `createConicGradient` since Phase 280** ([`docs/phases/280-the-contexts-four-missing-methods.md`](docs/phases/280-the-contexts-four-missing-methods.md), [finding 285](docs/findings/285-four-methods-the-context-did-not-have.md)): all four were **`undefined`** on the context object, where it already carried 56 other methods — so `reset()` and `createConicGradient()` threw at the call site and a hit test had no fallback. `reset()` puts every state property back, empties the path, makes the transform identity and **discards** the state stack (a `restore()` after it must not resurrect what was saved — asserted).

**The trap is why the binding lives in `DomHtmlBindings.cpp`:** `to_js_value` copies `fillStyle`, `strokeStyle`, `lineWidth` and `globalCompositeOperation` onto the object as **own data properties**, and an own property shadows the live read in `JsValue::get_property`, so a `reset()` that fixed only the renderer left the object answering `#ff0000` — found by `delete g.fillStyle`. `isPointInStroke` is within half the line width of a segment, and an **open** subpath has no closing segment, which is where it deliberately differs from `isPointInPath`. `createConicGradient` is a third `CanvasGradient::Type`, sampled clockwise from `startAngle` (y grows down) over a full turn. `CanvasPattern` became a paint in Phase 370, and `setTransform` is sampled; `isPointInStroke` ignores `lineCap: round`/`square`, `lineJoin: miter` and `miterLimit`.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/280-canvas-2d-reset-and-patterns.cpp`

## Described in

[`docs/phases/280-the-contexts-four-missing-methods.md`](docs/phases/280-the-contexts-four-missing-methods.md), [`docs/findings/285-four-methods-the-context-did-not-have.md`](docs/findings/285-four-methods-the-context-did-not-have.md); HTML §4.12.5.1

## Note

Attack the suite, not only the code: a conic gradient with stops at 0, 0.25, 0.5 and 0.75 asserted at **all four** cardinals, because reversing the angle still answers red at east and the first three-point version passed it
