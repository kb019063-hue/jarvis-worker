# Phase 1703: a `<use>` instance's viewport is the percentage basis inside it

This is the piece
[Phase 1700](../phases/1700-a-nested-svgs-own-diagonal-is-the-percentage-basis-inside-it.md)
recorded as still open, in
[task 1703](../tasks/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md).
It fails [finding 1703](../findings/1703-the-instance-viewport-was-nobody-s-ancestor.md).

## What was wrong

The percentage basis of a stroke length is the normalised diagonal of the
viewport the element **is painted in** (SVG 2 §7.10). Phase 1700 answered that
for a nested `<svg>` by walking the DOM to the nearest enclosing `<svg>` —
correct there, because the viewport is an ancestor. A `<use>` instance's
viewport is nobody's ancestor:

- `<use width="40" height="40">` over a `<symbol viewBox="0 0 20 20">` draws
  the symbol's children in a **20×20** user space. The walk found the root
  `<svg>` and answered its 101.823 diagonal: a `stroke-width: 50%` from a
  stylesheet painted 50.91 units where the instance asks for 10.
- `<use width="40" height="40">` over an `<svg width="10" height="10">` draws
  the children in **40×40**, while their nearest `<svg>` ancestor still says
  10×10: the walk answered 10, and 50% painted 5 units instead of 20.

The **attribute** path was never wrong, and that is the tell: `render_element`
already hands `ref_size` — the painter's own diagonal — to
`apply_style_property` and `parse_inline_style_attr`, so `stroke-width="50%"`
written on the rect answered the instance all along. Only the stylesheet path,
through `SvgFontCascade`, asked the DOM.

## What changed

`src/render/SvgRenderer.cpp`, threading the painter's knowledge into the
cascade as a value rather than by asking the tree:

- **`SvgViewportBasis`** (Phase 1700's struct) is now passed explicitly:
  `resolve_element_style(el, parent, ref_size, cascade, viewport)`,
  `apply_svg_font_cascade(…, viewport)`, `SvgFontCascade::resolve(…, viewport)`,
  `resolve_element(…, viewport)` and `resolve_paints(…, viewport)`.
- **`render_element`** builds `{ref_w, ref_h, ref_size}` where it paints and
  hands it on — so a symbol instance's children get `sym_ref_w`/`sym_ref_h`,
  a resized `<svg>` instance's get the use's `width`/`height`, a nested
  `<svg>`'s get its own, and the root's children get the root's. One rule,
  because it is the painter's own viewport in every case.
- **The symbol's own style** (`apply_svg_font_cascade(symbol_style, target, …)`)
  is resolved in the viewport the `<use>` sits in, which is where its own
  percentages belong.
- **`TextCollector`** hands `{m_ref_w, m_ref_h, ref_size}` to a `tspan`, so a
  percentage on text inside an instance is the instance's too.
- **`basis_for`, the DOM walk, stays** — for the script-facing computed-style
  reader and the bbox helpers, which have no paint context and where the
  nearest enclosing `<svg>` remains the best answer there is. Its own comment
  now says which of the two callers it serves.

## How it was verified

- **`tests/suites/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.cpp`**,
  five documents, measured by painting, all from a **stylesheet** (the
  attribute path is the control that must not move):
  1. a `<symbol viewBox="0 0 20 20">` instanced 20×20 at (10, 10), where the
     10-unit band around the rect is device x ∈ [15, 29] and the root's basis
     would paint [-5.5, 49.5] — device x=12 and x=32 separate the two;
  2. the same document with `stroke-width="50%"` as an **attribute**, compared
     pixel for pixel against (1) over the whole scanline;
  3. a `<use>` of an `<svg width="10" height="10">` resized to 40×40, whose
     band is device [5, 27] at the instance's 20 units and [7.5, 19.5] at the
     target's own 10 — device x=24 is ink only under the instance's basis;
  4. the same declaration in the root viewport, which still takes the root's
     diagonal (Phase 1700's answer, unchanged);
  5. a `50%` on a `<g>` inside the symbol, inherited by the rect, resolved
     against the symbol's viewport too.
- **The suite fails on the base** at line 55 (`blank(symbol_image, 12, 22)`:
  the DOM walk paints ink there).
- All 21 SVG suites pass, including Phase 1700's nested-`<svg>` suite, and
  `make reftests` reads its ledger exactly (502 pairs, 373 agree, 129
  recorded, 0 ungraded).

## What is still open

- A `<symbol>` **with no `viewBox`**, whose user space is the instance's
  `width`/`height`: the painter treats it as this phase's rule says, and the
  suite's symbol case has a viewBox, so that arrangement is unwritten rather
  than unknown.
- `getComputedStyle` still answers a percentage as written (as CSSOM and SVG 2
  both say it should), so nothing here is visible to script, and no
  script-facing reader needed a change.
