# A 2D context has no `canvas`: `ctx.canvas` is `undefined`, so `ctx.canvas.width`, `ctx.canvas.toDataURL()` and `drawImage(other.canvas, 0, 0)` throw

Found by the landing session on 8 December 2026 on the page that tried #975
(source-over in premultiplied space; Ternik), and older than it: `main` at
`32f024b` and `main` with #975 answer alike. In Chromium 158.

| the script | here | Chromium 158 |
| :--- | :--- | :--- |
| `var c = document.createElement('canvas'), x = c.getContext('2d'); typeof x.canvas` | `"undefined"` | `"object"` |
| `x.canvas === c` | `false` | `true` |
| the same for a `<canvas>` that is in the page | `"undefined"`, `false` | `"object"`, `true` |
| `x.canvas.toDataURL()` | throws a `TypeError` | a `data:image/png;base64,` address |
| `a.drawImage(b.canvas, 0, 0)`, `a` and `b` two contexts | throws a `TypeError` | draws |

The canvas itself is whole: `c.toDataURL()`, `a.drawImage(c, 0, 0)` and
`c.getContext('2d') === x` answer as the browser does. Only the way back
from the context to its canvas is missing, and a library that is handed a
context and wants its size (`ctx.canvas.width`) has none.

**Resolved in Phase 1001** ([phase](../phases/1001-a-2d-context-answers-for-its-canvas.md),
[finding](../findings/1001-a-2d-context-had-no-canvas.md)): HTML and offscreen
2D contexts now have their interface's readonly prototype `canvas` getter.
It returns the original owner wrapper, including for detached HTML canvases
and non-Window offscreen contexts. The association survives resizing/reset,
is strongly traced while the context is reachable, and does not prevent
collection of an unreachable owner/context cycle. Existing reset/restore
self references are reported to the collector for that lifetime guarantee.
Classic and module workers expose the offscreen context constructor on both
their global bindings and `self`.

**Still open:** nothing in this associated-canvas task. This does not move
all 2D methods to prototypes or add OffscreenCanvas as a `drawImage` source;
those are separate canvas-completion work.

## Files

`src/js/DomHtmlBindings.cpp`, `src/js/JsInterpreter.cpp`, `src/js/Worker.cpp`,
`tests/suites/1001-a-2d-context-answers-for-its-canvas.cpp`, `tests/canvas/1001-*`,
`tests/canvas/check_1001.py`, `tests/canvas/cost_1001.py`.

## Described in

[Phase 1001](../phases/1001-a-2d-context-answers-for-its-canvas.md),
[finding 1001](../findings/1001-a-2d-context-had-no-canvas.md).

## Note

The independent oracle is Chromium 158, not jsdom's absent canvas backend.
The phase records native red/green, traced-lifetime checks and real PNGs.
