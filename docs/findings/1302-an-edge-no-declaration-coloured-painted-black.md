# Finding 1302 — An edge no declaration coloured painted the initial black, not `currentcolor`

**Severity:** incorrect border colour on every box whose `border-color` is left to its initial value, and on one that says `currentcolor` itself. CSS Backgrounds 3 §2.1 gives `border-color` the initial value `currentcolor`, which resolves against the element's used `color` — the cascade's *final* one, after every declaration has been read, in whatever order. The engine kept the initial `Color::black()` in the field and resolved an explicit `currentcolor` against the `color` as the declaration happened to find it, so a page that set `color` and drew a border with no colour of its own painted black where Chromium 158 painted the used colour.

**Repro:**

```html
<!doctype html>
<style>
  html, body { margin: 0; background: #ffffff; }
  div { width: 90px; height: 40px; margin: 10px; background: #ffee88; }
  .a { color: #cc0000; border: 8px solid; }
  .d { color: #8800aa; border-top: 8px solid; border-right: 8px solid #ff8800;
       border-bottom: 8px solid; border-left: 8px solid; }
  .e { color: #996600; }
  .e > span { display: block; border: 8px solid; height: 20px; }
</style>
<div class="a"></div>
<div class="d"></div>
<div class="e"><span></span></div>
```

Chromium 158.0.0 paints the used colour on every edge no declaration coloured — `#cc0000` on `.a`, `#8800aa` on three sides of `.d`, `#996600` on the child that only inherits the colour — and the engine painted `rgb(0, 0, 0)`. On the full probe (six boxes: the initial value, an explicit `currentcolor` read before and after the `color` that answers it, a mixed ring, an inherited colour, and `border-color: initial`) the two engines differed in **6,056** pixels before the change and **72** after; the 72 are the corner squares of the mixed ring where two colours meet, which is the separate diagonal split [Finding 1262](1262-one-colour-field-painted-all-four-edges.md) records. `getComputedStyle` read the initial edges back as `rgb(0, 0, 0)` before and reads Chromium's exact answer — three elements, four edges each — after.

**What changed:** the cascade now keeps the keyword. `ComputedStyle::border_color_currentcolor` is one bit per edge (top, right, bottom, left), set to all four by the initial state and by a declaration of `currentcolor`, `initial` or `unset`, cleared per edge by any declaration that colours it; the table-hint revert that copies `border_color` from the inline base copies the mask with it, so a restored colour is not re-resolved. The final pass of `resolve_style` (and of `resolve_pseudo_element` and `resolve_backdrop`, whose cascades end elsewhere) paints every still-set bit against the final `style.color` and zeroes the mask, so a style the cascade has finished holds no keyword — paint, the collapsed-border resolver and `getComputedStyle` all read the resolved colour. `ComputedStylePool::inherited_only`, which builds a text style with no cascade of its own, zeroes the mask and carries the parent's resolved ring instead of the initial black: `border-color` does not inherit and the border width stays 0 (nothing here paints a border), but the pool interns by value, and a text style that kept the initial black while the box it sits in resolved its `currentcolor` would split from that box in every intern — the `shared_computed_style_deduplicates_boxes_and_fragments` suite holds that count to eight, and it is what a text style beside its box compared equal by before this phase.

**Verification:** `make -j2 test` passes **1,151/1,151** engine suites (including `tests/suites/1302-currentcolor-resolves-to-the-final-color.cpp`) and **114/114** cross-origin checks. `make render-conformance` matches **87/88** pages with the one recorded RTL inline-order known failure (**88 of 88** accounted); the reftest `border_currentcolor_resolves_to_the_used_color` holds eleven pixels sampled from Chromium 158.0.0 — the initial value, the keyword read before the colour that answers it, a coloured edge beside uncoloured ones, and `border-color: initial`. `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass. See [Phase 1302](../phases/1302-currentcolor-resolves-to-the-final-color.md).

**Scope:** `border-color` only. `outline-color` resolves `currentcolor` where its declaration sits in the cascade and keeps doing so; `background-color: currentcolor` likewise; neither is named by this finding. The diagonal split of a corner where two border colours meet (the probe's 72 remaining pixels), multi-value `border-color` parse, side/direction ties beyond the RTL band fill, text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage remain open as [Finding 1262](1262-one-colour-field-painted-all-four-edges.md) and [Finding 1283](1283-row-perimeter-bands-measured-the-lines-widest.md) record. One more pre-existing defect observed on a probe of this phase, left open the same way: a text `<input>`'s border ring is not painted by the engine at all (Chromium draws the UA sheet's grey), which is present with and without this change and is input chrome rather than a colour question.
