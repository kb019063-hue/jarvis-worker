# Phase 571 — Canvas filter colours and lengths resolve against the canvas element

The Phase 406 row kept three clauses of `ctx.filter` open: drop-shadow's
unstated colour was hardcoded opaque black, the colour was recognised by a
`#`/`rgb`-prefix sniff rather than the CSS grammar, and `em`/`rem`/`pt` lengths
were rejected outright. Filter Effects resolves drop-shadow's missing colour to
`currentcolor` (the CSSWG resolved that for drop-shadow and box-shadow in
issue 2766), and §4.12.5.1.1 resolves `currentColor` in this API to the
computed `color` of the canvas element **at the time the colour is specified** —
the setter call, not the paint — falling back to fully opaque black when the
element is not in a document.

## What changed

`CanvasRenderingContext2D` now carries a `FilterEnvironment`, taken when the
`filter` setter runs: the owner element's computed `color` and font sizes,
resolved through the element's document's stylesheets
(`DocumentStyles::build_resolver` + `resolve_style`). An element that is not
connected to a document, or a context with no element at all, resolves to the
initial values — opaque black, 16px. Nothing re-resolves afterwards: the
resolved `FilterFunction` is what save/restore carries, so a filter answers
with the element's colour as of its set, which is the specification's "at the
time the colour is specified".

`parse_drop_shadow` reads its colour tokens with `Color::try_parse(token,
colour, element_colour)` instead of the prefix sniff: named colours,
`#rgb`/`#rrggbb`, `rgb()`/`rgba()`, `hsl()` in both syntaxes, `transparent`,
and the `currentcolor` keyword itself all parse, and a colour can no longer be
mistaken for an offset. `FilterFunction` gains `color_is_currentcolor`, set
when the value spells the keyword (or when no colour was stated, which is the
same resolution) and left false for a colour that merely *depends* on
`currentcolor`; the default `false` keeps every existing explicit-colour
assertion green.

`parse_length` accepts the units a page writes: `em` and `ex` against the
element's font size (`ex` at half), `rem` against the document root's, and the
absolute units `pt`, `pc`, `in`, `cm`, `mm` and `q` at their CSS-px constants.
A bare number is still only zero, and a percentage still has nothing to
resolve against, so it stays invalid — as does `url()`, whose SVG
`<filter>` reference is a separate phase.

## Oracle

The six `tests/suites/571-*.cpp` files load a page whose `canvas` rule gives
the element `color: rgb(0, 128, 0)` and `font-size: 20px`, whose `body` rule
says 16px, and whose `html` rule says 24px — so `em` (20), `rem` (24) and
`9pt` (12) land at three different offsets from the same 8×8 square, and a
resolver that asked the wrong element puts the shadow where the assertion is
not. They assert the green shadow of an unstated colour and of `currentcolor`
spelled out, the shadow staying green when the element is recoloured *after*
the set (the colour was fixed at the set), the four unit offsets
pixel-exactly, the full colour grammar (`rebeccapurple`, `hsl()`, `rgba()` at
half alpha, `transparent`, `#rgb`, colour-first order), save and restore
returning the colour that went in, and the values that must still be refused
(`url()` in three spellings, one-argument `drop-shadow`, percentages, `1cqw`,
two colours, bare non-zero numbers).

## Verification

- Red proof: stashing `src/render/Canvas2D.cpp` and
  `include/litebird/render/Canvas2D.hpp` and rebuilding, the run aborted in
  the 571 suite — the old code neither recognised `currentcolor` nor took the
  element colour for the unstated one, so no green shadow appeared anywhere
  the suite looks for it.
- `make test`: all **600 engine test suites** passed; the cross-origin
  Window/Location/MessageChannel suite passed **114 checks** with 0 failures.
- `make test262`: **15,368**/15,686 (98.0%); `make wpt`: **9,570**/9,824
  subtests, all 254 failures accounted for by the expected-failure list;
  `make dom-conformance`: **678/678**; `make url-conformance`: **1,188/1,188**;
  `make xml-conformance`: **1,718/1,718**; `make js-conformance`:
  **1,154/1,158** (the same four listed failures); `make diff-trees`:
  **1,500/1,500** (seed 20261110) with and without scripting.
- `make metrics`: **0** failures; `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py`, `python3 tools/ci/check_rows.py` and
  `git diff --check` all passed.

## What is still open

`url()` filters — an SVG `<filter>` reference needs the document's filter
elements and a second filter pipeline; the engine refuses the value, as a
browser does when the reference is empty. Percentages in `blur()`/`drop-shadow`
offsets have no reference box in this API and stay invalid, matching the
specification's silence. `OffscreenCanvas` has no element and resolves to the
initial values, unmeasured.
