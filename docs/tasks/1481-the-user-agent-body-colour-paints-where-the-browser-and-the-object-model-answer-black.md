# The user-agent body colour paints where the browser and the object model answer black

~~**The user-agent body colour paints `#222222` where the browser and the object model answer black** (found in
Phase 1388, [phase](../phases/1388-a-lone-css-wide-keyword-answers-the-cascade.md),
[finding](../findings/1388-a-lone-css-wide-keyword-never-reached-the-cascade.md)): the resolver's user-agent
sheet (`src/css/StyleResolver.cpp`) carries `body { color: #222222; }` — an invented floor — where Chromium's
user-agent sheet sets no colour at all, so the browser's body text and every `currentcolor` edge answer the
initial black. The object model's own sheet has no such rule, so `getComputedStyle` answers `rgb(0, 0, 0)`:
one engine, two cascades, two colours, and the painted one is the wrong one.

Measured on 28 December 2026 against Chromium 158.0.0 (`build/reference`) on a two-element page —
`border-width: 7px; border-style: solid` (no colour: the ring is `currentcolor`) and one line of unstyled
text: the engine paints the ring `(34, 34, 34)` where the browser paints `(0, 0, 0)`, the text ink differs
with it, **1,920 differing pixels of 480,000**; `getComputedStyle` answers `rgb(0, 0, 0)` in both engines on
`color` and `border-top-color` of both elements. `tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`
pins the divergence as known ("paints `#222222` / reads `rgb(0, 0, 0)` … each reader keeps its own") — the
suite holds both readers and would rather hold one answer.

**Still open:** remove the body colour from the resolver's sheet (the `dialog` rule's `#222222` stays — that
one the standard's own sheet carries), so text and `currentcolor` edges paint the initial black the browser
and the object model already answer; re-measure every door — paint pixels, the suite 1275 floor, and the
text-pixel assertions of any suite the sweep surfaces, each mended to the browser's answer.~~ **Done in Phase 1481**

## Files

`src/css/StyleResolver.cpp`, `tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`, `tests/`

## Described in

[phase 1388](../phases/1388-a-lone-css-wide-keyword-answers-the-cascade.md) ("Named beside it, left as rows"),
CSS 2.1 §14.1 (the initial `color`), HTML §Rendering 15.3.1 (the sheet that carries no body colour).
