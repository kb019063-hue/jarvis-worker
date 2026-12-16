# Phase 1147: a layered `background` and a `border-image` read back from their longhands

**Task:** [docs/tasks/963-a-layered-background-and-a-border-image-keep-their-text.md](../tasks/963-a-layered-background-and-a-border-image-keep-their-text.md)
**Finding:** [docs/findings/1147-a-shorthand-reads-what-its-layers-wrote.md](../findings/1147-a-shorthand-reads-what-its-layers-wrote.md)
**Suite:** `tests/suites/1147-layered-background-and-border-image-read-back.cpp`

Phase 963 made a computed `url()` absolute and left two reads open, measured
on the same probes: a multi-layer `background` shorthand kept its stored text,
and a `border-image` shorthand answered no shorthand at all. Both are this
phase's work, graded against Chromium 158 and jsdom 31 with
`tools/computed/1147-layered-background-border-image-probe.py` (15 cases, each
read of each case put to all three engines).

## What the references answer

Measured with the probe (page base `http://example.test/dir/index.html`; `…`
is `http://example.test/dir`):

| written | declared (both references) | computed (Chromium 158) |
| :--- | :--- | :--- |
| `background: url(x.png),url(y.png) red; background-color: blue` | `url("x.png"), url("y.png") blue` | `url("…/x.png") repeat scroll 0% 0% / auto padding-box border-box, rgb(0, 0, 255) url("…/y.png") repeat scroll 0% 0% / auto padding-box border-box` |
| `background: url(x.png),url(y.png)` | `url("x.png"), url("y.png")` | the same layers, `rgba(0, 0, 0, 0)` before the last image |
| `background: url(x.png) no-repeat 10px 20px, url(y.png) repeat-x blue` | `url("x.png") 10px 20px no-repeat, url("y.png") repeat-x blue` | per layer, components in Chromium's full order |
| `background: linear-gradient(red, blue), url(y.png) red` | `linear-gradient(red, blue), url("y.png") red` | `linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) …, rgb(255, 0, 0) url("…/y.png") …` |
| `background: url(x.png), url(y.png), url(z.png) no-repeat` | `url("x.png"), url("y.png"), url("z.png") no-repeat` | three layers, `rgba(0, 0, 0, 0)` before the last image |
| `background: red` | `red` | `rgb(255, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box` |
| `background-image: url(x.png), url(y.png)` (longhands only) | `""` | the composed two-layer form |
| the shorthand's longhands, computed | — | `url("…/x.png"), url("…/y.png")`, `repeat, repeat`, `scroll, scroll`, `0% 0%, 0% 0%`, `auto, auto`, `padding-box, padding-box`, `border-box, border-box`, `rgb(0, 0, 255)` |

Chromium 158 and jsdom 31 agree on the declared `background`'s shape — one
layer per image, the components that are not their initial value, position
before repeat, the colour last — and disagree on the computed one, where
jsdom's shorter form loses the per-layer components; the Phase 934 choice
(Chromium) stands. The declared colour is written when it is not
`transparent`: a shorthand without a colour reads none, however many layers
have components.

For `border-image`:

| written | declared | computed |
| :--- | :--- | :--- |
| `border-image: url(img.png) 30 round` on a style attribute | Chromium `url("img.png") 30 / 1 / 0 round`, jsdom `url("img.png") 30 round` | Chromium `url("…/img.png") 30 / 1 / 0 round` |
| `border-image: url(img.png) 30` | Chromium `url("img.png") 30 / 1 / 0 stretch` | the same with the absolute address |
| `border-image: url(img.png) 30 / 10 / 5 round space` | `url("img.png") 30 / 10 / 5 round space`, both | the same, absolute |
| the three longhands written one at a time | `""`, both | Chromium composes `url("…/img.png") 30 / 1 / 0 round`; jsdom writes the shorter form |
| no declaration | `""` | `none` |

The longhand reads agree in both references: `border-image-width` computes
`1` and `border-image-outset` computes `0` where nothing wrote them, and the
shorthand's grammar fills them in.

## What changed

`src/js/DomStyleBindings.cpp`:

- **The inline expansion of `background` takes comma lists.** The one-layer
  reader is lifted into `background_layer_from_parts`, and a comma list runs
  it per piece: one `BackgroundLayer` per piece, only the final piece allowed
  a colour (a colour elsewhere makes the whole shorthand invalid, CSS
  Backgrounds 3 §5.5), and every component stored as a `, `-joined list with
  one entry per layer — the component an omitted piece keeps is its initial
  value. The single-layer text takes the reader it always had, byte for byte.
- **The declared `background` composes** (`serialize_inline`): the layers'
  non-initial components in image, position [/ size], repeat, attachment,
  origin-box [clip-box] order, the colour after the final layer's components
  when it is not `transparent`.
- **The computed `background` composes from the per-layer lists**: each
  component list cycled to the image count, the colour prefixed to the last
  layer only, always — even the transparent one — and gradient arguments
  colour-normalized (`normalize_gradient_colors`), which is Chromium 158's
  `linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))` where the declaration
  wrote `linear-gradient(red, blue)`. The single-layer path keeps its shape
  and now composes the colour-only form too (`rgb(255, 0, 0) none repeat
  scroll 0% 0% / auto padding-box border-box` for `background: red`); the
  stored-text fallback stays for what cannot be composed (suite 934's
  single-layer gradient).
- **A computed `background-image` list reads back with one space after each
  comma**, as both references read it whatever spacing the declaration wrote.
- **`border-image` is a shorthand of its own** here for the first time:
  `ShorthandKind::BorderImage`, five longhands, `border_image_longhands` the
  parser (`<source> ‖ <slice> [/ <width> [/ <outset>]]? ‖ <repeat>`, the
  slash group written after the slice, `round space` a two-word value, the
  slash taken out of `30/10`), the initials `1` and `0` in the initials
  table. The declared shorthand composes through the grammar's slash group in
  the inline object and in the block, the computed shorthand composes the
  five computed longhands (an omitted one its initial value) and answers
  `none` when all five are at their initials, and the block-built rule path
  stores the five longhands as the shorthand's expansion so a rule element
  reads what a style attribute reads.

## Verification

- The probe, three engines, fifteen cases:

  ```
  python3 tools/computed/1147-layered-background-border-image-probe.py --references
  ```

  Every engine read matches Chromium 158's answer on every case — including
  the four places jsdom 31 differs and the Phase 934 choice stands (the
  layered computed form, the border-image slash tail, the longhands-only
  compositions). Before this branch the engine missed the declared layered
  composition, the computed layered form, the border-image shorthand whole,
  and the computed `1`/`0` width and outset.
- `make test` passes 1,032 engine suites — 1,031 and this phase's
  `tests/suites/1147-layered-background-and-border-image-read-back.cpp`, which
  pins the probe's answers (the layered declared and computed texts, the
  per-layer longhand lists, the border-image grammar forms, the longhands
  written one at a time, and the `none` of an element with no
  `border-image`).
- Suite 934's three stale lines are re-pinned: `#layer` reads the composed
  two-layer form (Chromium 158's), and `#reset` and `#color` compose the
  colour-only full form instead of the bare colour.
- `make conformance`, `make js-conformance`, `make dom-conformance`,
  `make url-conformance`, `make xml-conformance`, `make wpt`,
  `make diff-trees`, `make diff-xml` (see the pull request for the numbers),
  `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main` are clean.

## Still open

A single-layer gradient keeps the Phase 934 fallback (`rgb(0, 128, 0)` for
`background: linear-gradient(red, blue) yellow`) — the layer list cannot read
as images until gradient pieces normalize, which is its own work. The
computed `background-image` longhand keeps the gradient's written colours
outside the composed shorthand; Chromium normalizes them. Gradient colour
stops with positions (`red 50%`) stay as written in the composed shorthand.
The `mask-border-*` properties are the prefixed border-image set, not this
shorthand's, and stay as they are.
