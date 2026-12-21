# Phase 1302 — A border colour no declaration set resolves to the cascade's final colour

**Finding:** [Finding 1302](../findings/1302-an-edge-no-declaration-coloured-painted-black.md)

`border-color`'s initial value is `currentcolor` (CSS Backgrounds 3 §2.1): an edge no declaration coloured paints the element's used `color`, and an explicit `currentcolor` resolves against that same colour — the cascade's final one, after every declaration has been read, in whatever order. The engine kept the initial `Color::black()` in `ComputedStyle::border_color` and resolved an explicit keyword against the `color` as the declaration happened to find it, so a box that set `color` and drew a border with no colour of its own painted black where Chromium 158 painted the used colour: **6,056** differing pixels on the six-box probe, and `getComputedStyle` reading `rgb(0, 0, 0)` back where Chromium reads the used value.

## What changed

- `ComputedStyle::border_color_currentcolor` carries the keyword as one bit per edge (top, right, bottom, left). The initial state sets all four; a declaration of `currentcolor`, `initial` or `unset` sets the bit of the edge(s) it writes; any declaration that colours an edge clears its bit. The one path that copies `border_color` wholesale — the table-hint revert from the inline base — copies the mask with it, so a restored colour is not resolved a second time.
- The final pass of `resolve_style` paints every still-set bit against the final `style.color` and zeroes the mask. `resolve_pseudo_element` and `resolve_backdrop` end their cascades elsewhere and run the same pass, so every style the cascade has finished holds a colour and no keyword — paint (`DrawBorderCommand`), the collapsed-border resolver and `getComputedStyle` all read the resolved value without knowing the keyword existed.
- `ComputedStylePool::inherited_only`, which builds a text style with no cascade, zeroes the mask and carries the parent's resolved ring rather than the initial black: the border width stays 0 and nothing here paints a border, but the pool interns by value, and a text style that kept the initial black while the box it sits in resolved its `currentcolor` would split from that box in every intern — the `shared_computed_style_deduplicates_boxes_and_fragments` suite holds that count to eight.
- `tests/suites/1302-currentcolor-resolves-to-the-final-color.cpp` holds the resolver's contracts: the initial value against a declared `color`, the keyword resolved after a later higher-specificity `color`, a mixed ring where one edge keeps its own declaration, `border-color: initial`, and the display list carrying the resolved colour. The reftest `border_currentcolor_resolves_to_the_used_color` holds eleven pixels sampled from Chromium 158.0.0.

## Verification

- `make -j2 all`: builds `build/litebird`.
- `make -j2 test`: **1,151/1,151** engine suites pass and the cross-origin Window/Location and MessageChannel suite passes **114/114**.
- `python3 tools/conformance/render_check.py`: **87/88** render reftests match their reference pixels and the one remaining failure is the recorded RTL inline-order known failure (**88 of 88** accounted for).
- The six-box probe against Chromium 158.0.0 went from **6,056** differing pixels to **72**; the 72 are the corner squares of the mixed ring where two colours meet — the diagonal split Finding 1262 records — and are unchanged by this phase. `getComputedStyle` on the same page agrees with Chromium on all twelve edges (three elements, four edges each), and a collapsed table whose cells draw `border: 3px solid` under `color: #cc0000` paints its bands red in both engines where the engine painted black before.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass.

## Scope

This measures `border-color`'s currentcolor resolution — the initial value and the keyword — against Chromium 158, at the cascade's end. `outline-color` and `background-color` resolve `currentcolor` where their declarations sit and are untouched. The diagonal corner split (the probe's 72 remaining pixels), multi-value `border-color` parse, side/direction ties beyond the RTL band fill, text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage remain open, and the pre-existing observation that a text `<input>`'s border ring is not painted at all is recorded in the finding and left open with them.
