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

**Still open:** `CanvasRenderingContext2D.prototype.canvas`, a getter that
returns the context's canvas.
