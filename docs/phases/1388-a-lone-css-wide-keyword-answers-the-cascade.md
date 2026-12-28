# A lone CSS-wide keyword answers the cascade, not only getComputedStyle

**Phase 1388** closes the row of task 1344 (finding 1344's second filed
row): a shorthand's single CSS-wide keyword is the whole declaration
(CSS Cascade 5 §2), and `getComputedStyle` resolved it — reading the
parent's used value — while the paint cascade dropped it. The style object
resolves the keyword where it normalises the declaration; the sheet's
cascade (`expand_shorthand` splitting into per-longhand declarations, then
`apply_longhand` parsing each) read the raw text, and a length or colour
parser does not know a keyword, so the longhand kept its initial value
while the element's used style diverged from the browser's. Measured on 22
December 2026: `margin: inherit` under a parent with `margin: 11px`
computed `11px` in both engines and painted differently; `border-width:
inherit` under a parent with `7px` computed `7px` in both and drew no ring;
`border-color: inherit` under a red ring computed `red` in both and drew
`currentcolor`.

The law the cascade follows now, in one place: **the declaration is the
keyword, so the property takes the keyword's cascade meaning before the
property chain reads the text.** The gate sits at the top of
`apply_longhand` (`src/css/StyleResolver.cpp`), right after the `var()`
resolve, and answers `inherit` from the parent's computed style
(`m_inherit_parent`, live for the length of the cascade) and
`initial`/`unset` from the initial one, per family:

- the margin, padding and inset longhands — the physical spellings and the
  logical ones, mapped through the same `logical_physical_side` the
  branches below use — copy the edge's pixels, its percentage share, its
  `calc()` parts and the `auto`/set flags; `padding` clamps at zero (CSS
  2.1 §8.4); a deferred `calc()` slot is cleared with the answer;
- `border-*-width` copies the edge; the initial is `medium`, which this
  engine's own thin/medium/thick mapping reads as 3px (CSS Backgrounds 3
  §2.1) — not the style's stored default, which is the used 0;
- `border-*-style` copies the edge; the initial is `none`;
- `border-*-color` copies the edge and the parent's per-side
  `currentcolor` bit (finding 1302's store); `initial`/`unset` set the bit,
  so the initial colour resolves against the cascade's final `color` in the
  same final pass an explicit `currentcolor` does.

The margin, padding and inset shorthands already split a lone keyword into
per-side longhands carrying it, so the one gate covers their shorthand and
longhand doors together. The `border` shorthand read a bare keyword as a
width token; its own lone-keyword branch now expands to the per-side
width/style/colour longhands carrying the keyword (revert/revert-layer
too, which the parsers answer as they did), and `border: inherit` under
`3px solid green` copies every side.

## What the probes surfaced, and mended

The probe pages measured the doors as pixels and found the store's own
faults beside the keyword's, each verified in Chromium 158.0.0 before it
was mended:

- **A width paints only where a style draws.** The box and fragment paint
  sites emitted a ring for any non-zero width, and layout reserved it,
  with `border-style` none (the engine's `border-width: initial` on the
  task's own probe kept a 3px ring where the browser paints none). The used
  border is now `used_border` (`include/litebird/css/StyleResolver.hpp`):
  `none` and `hidden` collapse the edge to zero — CSS 2.1 §8.5.3's law — at
  every consumer: `painted_border` and `apply_style_edges` (the layout
  dimensions), `horizontal_spacing`/`vertical_spacing` (the intrinsic
  widths), the collapsed-border winner, the float/table edge copies, and
  the two paint sites require a drawing style. `box_sizing_and_constraints`
  expected the old reservation-without-style answer (240/160); the browser
  lays the same page at 230/170 and the suite holds the browser's numbers
  now.
- **`border-width: initial` is `medium`.** The keyword gate answers 3px,
  and with the style-gated store it paints a 3px ring exactly where the
  browser does — a width declared `initial`/`unset` under a drawing style,
  and no ring under `none`.

## What holds it

- `tests/suites/1388-a-lone-css-wide-keyword-answers-the-cascade.cpp` — one
  page, twenty-six exact pixels, every one read off the browser's
  screenshot: the margin door, the width door (inherit and initial),
  `border-style: inherit` under `none` (no ring) and under `solid` (the
  ring), the colour door (inherit red, initial `currentcolor`), the
  `border` shorthand's lone keyword, `inset: inherit` at the parent's
  offsets, and `padding: inherit` under 0 and under 9px.
- The reftest `border_lone_css_wide_keyword_reaches_the_cascade` in
  `tests/render/reftests.json` — the same page, twenty-three pixel
  assertions, each measured in Chromium before it was written.
- The three single-case probe pages of the task's hour, re-measured with
  the finding's harness: **220 / 1,407 / 1,036 differing pixels before the
  change, 0 / 0 / 0 after** — `getComputedStyle` agreed throughout, on
  every door, as it did before.
- `tools/watch/try.sh` on the fifteen-line wide trial page (the keyword
  family: the three shorthands, the longhands, the logical spellings, the
  `border` shorthand's keyword): **main 9 lines off the browser, the pull
  request mends 7 and LOST 0**.

## Gates

`make -j2 test` passes **1,213/1,213** engine suites and **114/114**
cross-origin checks; `make render-conformance` matches **91/91** reftest
pages (was 90; the new one) and **41/41** body-origin pages, the canvas
harness **45,016/45,016**; `python3 tools/ci/check_suites.py`,
`tools/ci/check_docs.py --base origin/main`, `make check-numbers` and
`git diff --check` are clean.

## Named beside it, left as rows

Two neighbours the probes measured are not this row's and did not move,
each with its own evidence on `main`:

- **The user-agent sheet's `body { color: #222222 }` paints every
  currentcolour ring `#222222`** where the browser paints black: a page
  with only `border-width: 7px; border-style: solid` draws a `#222222`
  ring on `main` (`--dump-paint` says so) and a black one in the browser,
  while `getComputedStyle` answers `rgb(0, 0, 0)`. The engine's text paints
  the same reading colour everywhere; the object model's default and the
  paint store disagree. A row of its own.
- **The engine's stored border width is the used width, the browser's is
  the computed one.** The style's default is 0 where the browser computes
  `medium`: a `border-width: inherit` under a parent with no border takes 0
  here and the browser's 3px there, and `border-style: solid` alone
  reserves nothing. The engine's inline-band machinery (`has_bdr`, the
  spacers) and 1,213 green suites store the used width; a computed-medium
  shift is a store-wide row, not a keyword's.

## Files

`src/css/StyleResolver.cpp` — the keyword gate at the top of
`apply_longhand`, the `border` shorthand's lone-keyword expansion;
`include/litebird/css/StyleResolver.hpp` — `used_border`;
`src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp` — the used
border at the consumers; `src/render/PaintCommand.cpp` — the drawing-style
guard at the two ring sites; `tests/test_suite.cpp` — the box-sizing
numbers to the browser's; `tests/suites/1388-a-lone-css-wide-keyword-answers-the-cascade.cpp`
and `tests/render/reftests.json` — new.

## Described in

[task 1344](../tasks/1344-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.md)
(the row of AGENTS.md's table),
[finding 1344](../findings/1344-the-invalid-value-colours-the-edges-that-parse.md),
[finding 1388](../findings/1388-a-lone-css-wide-keyword-never-reached-the-cascade.md),
CSS Cascade 5 §2, CSS Values 4 §2, CSS 2.1 §8.4–8.5.
