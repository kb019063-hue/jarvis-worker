# An `<svg>` has no `createSVGMatrix()` or `createSVGPoint()`, a matrix has five methods of eleven, and `getBoundingClientRect()` of what is in an `<svg>` is empty

What is left beside Phase 920, measured on 8 December 2026 by the landing
session against Chromium 158, on `main` at `3b6e1d5` with #920 (78
questions; 21 as Chromium has them before it and 67 with it, none lost:
`getCTM()` and `getScreenCTM()` of 28 elements in nested viewports all
agree, and a matrix has `inverse()`, which throws `InvalidStateError` of one
that has none).

| asked | here | Chromium |
| :--- | :--- | :--- |
| `typeof svg.createSVGMatrix`, `typeof svg.createSVGPoint` | `undefined`, `undefined` | `function`, `function` |
| a matrix's `inverse`, `multiply`, `translate`, `scale`, `rotate` | functions | functions |
| its `scaleNonUniform`, `flipX`, `flipY`, `skewX`, `skewY`, `rotateFromVector` | `undefined` | functions |
| `typeof DOMMatrix` | `undefined` | `function` |
| `getBoundingClientRect()` of a `<rect x=1 y=2 width=10 height=10>` in a nested `<svg x=30 y=40>`, the outer one at (10, 20) | `0 0 0 0` | `41 62 10 10` |
| `getBoundingClientRect()` of that nested `<svg>` | `0 0 0 0` | `40 60 17 17` |

Without `createSVGPoint()` a page cannot do what `getScreenCTM().inverse()`
is for: carrying a pointer's position into an element's own coordinates
(`p.matrixTransform(m)`).

**Still open:** all of it.
