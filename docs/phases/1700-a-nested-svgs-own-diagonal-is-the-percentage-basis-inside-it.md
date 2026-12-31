# Phase 1700: a nested `<svg>`'s own diagonal is the percentage basis inside it

This is the last item
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
still named, and the one
[finding 1521](../findings/1521-the-stroke-geometry-ignored-the-stylesheet.md)
wrote down where it built the basis. It fails
[finding 1700](../findings/1700-the-percentage-basis-was-the-roots-diagonal.md).

## What was wrong

SVG 2 resolves a percentage stroke length against the **normalised diagonal
of the current viewport**, `sqrt(w² + h²) / sqrt(2)`. Phase 1521 gave
`stroke-width` and `stroke-dashoffset` that basis, and Phase 1639 gave
`stroke-dasharray` the same, by way of `SvgFontCascade` — the cascade the
painter builds **once, for the outermost `<svg>`**. So every percentage in the
document resolved against the root's diagonal, whatever viewport it was
actually drawn in:

```
<svg width="120" height="80">                      root diagonal 101.823
  <svg x="10" y="10" width="40" height="40"
       viewBox="0 0 40 40">                        its own diagonal 40
    <rect … stroke-width="50%"/>                   painted 50.91, not 20
  </svg>
</svg>
```

The same 50.91 appeared in a dash phase (`50%` of a 5 5 pattern is 7.678
modulo the period inside the nested viewport, 0.91 at the root) and in a dash
list (`50% 50%` is 17.678 on and off inside, 50.91 at the root). The code said
so where it built the basis: "the cascade is built for the root viewport, so a
nested `<svg>`'s own diagonal is not known here (finding 1521)".

## What changed

`src/render/SvgRenderer.cpp`, in `SvgFontCascade`:

- **`basis_for(el)`** returns the viewport an element's percentages resolve
  against: the outermost `<svg>` keeps the basis the cascade was built with —
  the document's viewport for an inline `<svg>` in a page, which is what Phase
  1521 measured and what must not move — and an element inside a nested
  `<svg>` takes that `<svg>`'s own. It walks to the nearest enclosing `<svg>`
  and asks **`svg_viewport_of`**, the helper the geometry code already uses
  for exactly this question: its `width`/`height` resolved against the
  enclosing viewport (so `width="50%"` of a 120×80 root is 60, not 150), or
  its `viewBox` where it has one, since that is the coordinate system the
  children draw in. The result is cached per `<svg>` — the viewport holds for
  every child of it.
- **The three sites that read the basis** now read that one: the `%` fast
  path for `stroke-width` and `stroke-dashoffset`, the lazy `CalcContext`'s
  `percent_basis` (which a math function with a percentage in it needs), and
  the viewport pair handed to `svg_dasharray_resolve` (both for the computed
  list and for the used one the canvas paints).

The basis is asked for **lazily**, at the first value that is actually a
percentage or a math function: a plain number, a px length or a keyword is
what nearly every element has, and a walk to the nearest `<svg>` per element
is not free on a deep tree (finding 1521 measured that class of cost at
221.8 s against 6.1 s once already).

## How it was verified

- **`tests/suites/1700-svg-percentage-lengths-under-a-nested-svg.cpp`**, six
  documents and ten assertions, each a pixel that separates the root's basis
  from the nested one, measured by painting rather than by reading a computed
  value (computed style keeps the `%`, as SVG 2 says it should):
  `stroke-width: 50%` inside a 40×40 viewport whose band is device x ∈ [20, 50]
  and would be [4.5, 65.5] at the root's; `stroke-dashoffset: 50%` against the
  same offset written out twice, as 17.678 (the nested basis) and as 50.91
  (the root's), so the image is proved equal to the first and not the second;
  `stroke-dasharray: 50% 50%`; a nested `<svg>` sized `50%`×`50%` of its
  parent, whose diagonal is therefore 50.99 and owes a 25.49-unit stroke; and
  two `<svg>` levels deep, where the inner one's 20-unit diagonal is the basis
  and neither the middle one's 40 nor the root's.
- **The suite fails on the base** at its first discriminating pixel
  (`blank(sized_image, 14, 30)`, line 48): the old basis paints ink there.
- Suites 1521, 1639 and 1352 still pass, which is the root basis not moving.

## What is still open

- **A `<use>` instance of a `<symbol>`**. The basis is found by walking the
  DOM ancestors to the nearest `<svg>`, and a `<symbol>` is not one: a
  percentage on the symbol's children resolves against the `<svg>` that holds
  the symbol, not against the viewport the instance is given by the `use`
  element's `width`/`height` and the symbol's `viewBox`. The same walk would
  need the painter's instance depth (the `depth`, `target_tag` and
  `in_symbol_instance` the renderer already carries) threaded into the
  cascade, which is a phase of its own rather than a special case here.
- **`<svg>` inside a `<foreignObject>`** and other reparented paint contexts
  are untested by this suite; the walk asks the DOM, and a context whose
  viewport is not a DOM ancestor's would be wrong in the same way `<use>` is.
