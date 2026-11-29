# Finding 571 — The shadow was black and the units were px-only

`parse_drop_shadow` hardcoded `Color(0, 0, 0, 255)` for the colour the CSS
value does not state, recognised colours only by a `#`/`rgb` prefix sniff, and
`parse_length` accepted nothing but `px` and a bare zero. A page that styled
its canvas green and asked for `drop-shadow(12px 0)` got a black shadow, and
`drop-shadow(12px 0 currentcolor)`, every named colour, `hsl()`, and every
`em`/`ex`/`rem`/`pt` length threw the whole value away — where Filter Effects
makes the missing colour `currentcolor` (CSSWG issue 2766) and §4.12.5.1.1
resolves that keyword to the canvas element's computed `color` at the time the
colour is specified, with fully opaque black when the element is not in a
document.

**Phase 571** takes the environment at the setter: the owner element's
computed `color` and font sizes through its document's stylesheets, falling
back to the initial black and 16px when the element is not connected or there
is no element. The colour is read by `Color::try_parse` against the full CSS
`<color>` grammar, with `currentcolor` and an unstated colour both resolving
to the element colour at set time and never again
(`FilterFunction::color_is_currentcolor` records which it was). Lengths take
`em`/`ex` from the element's font size, `rem` from the root's, and the
absolute units from the CSS-px constants; percentages and `url()` stay
refused.

`tests/suites/571-canvas-filter-drop-shadow-colour.cpp` pins the green shadow
of an unstated colour and of `currentcolor`, the colour fixed at the set (an
element recoloured afterwards repaints the old colour), `em` = 20px, `rem` =
24px and `9pt` = 12px from one 8×8 square, the grammar pixel-exactly
(`rebeccapurple` → 102,51,153; `hsl(120, 100%, 50%)` → 0,255,0;
`rgba(255, 136, 0, 0.5)` over the transparent backdrop → 255,136,0,128), the
round trip through save/restore, and the refusals. The suite went red first:
with the old sources restored the run aborted on the `currentcolor` shadow the
old parser threw away. It passed as part of `make test` (**600 engine
suites**, plus **114/114** cross-origin checks).

**Still open:** `url()` filters, which need the document's SVG filter
elements; percentages, which have no reference box in this API.
