# Setting a canvas's `width` does not reset the context's transform

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5`. A canvas 20 by 20, `x` its 2D context:

```js
x.translate(3, 3); c.width = 20; x.fillStyle = '#00f'; x.fillRect(5, 5, 8, 8);
```

| the pixel | here | Chromium |
| :--- | :--- | :--- |
| (5, 5) | `0,0,0,0` | `0,0,255,255` |
| (13, 13) | `0,0,255,255` | `0,0,0,0` |

The rectangle is drawn at (8, 8): the translation is still there. It is the
same with `c.width = 21`. In Chromium, setting `width` or `height`, to any
value and to the one it has, puts the context back into its default state
(HTML's text on the canvas element says so, as far as the landing session
remembers it; it was not opened). The bitmap is cleared here and the clip is
dropped;
the transform stays. Whether `fillStyle`, `filter`, `globalAlpha`, the
line styles and the saved states are reset was not asked.

**Still open:** the transform, and the rest of the state, which is to be
measured first.
