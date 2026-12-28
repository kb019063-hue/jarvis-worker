# Phase 1198: A line box of `normal` is the face's metrics, not a flat 1.25em

Row `docs/tasks/1070-an-open-dialog-is-one-pixel-taller-than-the-browser.md`
(stuck through by this phase), [finding 1198](../findings/1198-each-part-of-the-metrics-is-rounded-before-they-are-added.md).

## What was wrong

`ComputedStyle::effective_line_height()` answered `line-height: normal` --
nothing declared, or the keyword itself -- with `font_size * 1.25f`. A 16px
line was therefore 20 high and a 100px line 125, where Chromium 158 draws the
face's own ascent, descent and line gap, **each rounded to a whole pixel and
then added**: on this machine's DejaVu (hhea 1901, -483, 0 over 2048) that is
15 + 4 + 0 = 19 at 16px and 93 + 24 = 0 + 117 at 100px. The rounding of each
part is not the rounding of the sum: 116.4 would round to 116, and the
browser says 117.

The same flat multiple was written out by hand in four more places:
`LayoutBox.cpp`'s word-wrap measure (`line_h`) and its standalone `<br>`, and
`PaintCommand.cpp`'s two standalone-text-node paths, which paint the lines
layout placed. And an open dialog is exactly the height of the lines in it,
so the dialog the row is named for was 26 high here against the browser's
25, and the block after it sat a pixel low -- `main` has the identical
fault, which is why the row was its own and not a regression of #1070.

Two readings of suite 990's control rows recorded the same defect from the
other side: `x8` and `x9` (a padded, bordered span in a flex host) were 24.5
and 62 here where the browser has 24 and 61, and their rows could only be
written `>24` and `>61` to pass.

## What changed

`include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`:

1. **`TrueTypeFont` reads hhea's lineGap** (`m_line_gap`, the int16 at
   hhea + 8), beside the ascent and descent it already read.
2. **`FontRenderer::line_face()`** is the one place a line box's face is
   chosen (the element's family at the weight and width, else the loaded
   bold or regular face); `em_ascent_descent` and the new function below both
   call it, so the two cannot pick differently.
3. **`FontRenderer::normal_line_height()`** scales the three metrics and
   rounds each with `lround` before adding them, as Chromium's
   `SimpleFontData` does; with no face loaded it answers the old flat 1.25em,
   which nothing can draw with anyway.

`include/litebird/css/StyleResolver.hpp`: `effective_line_height()`'s
`normal` arm calls it (the header already included a render header, so the
layering is unchanged). Declared numbers, percentages and lengths answer
exactly as before.

`src/layout/LayoutBox.cpp`: the word-wrap `line_h` and the standalone `<br>`
go through `effective_line_height()` instead of their own `1.25f`.
`src/render/PaintCommand.cpp`: the two standalone-text-node paths do the
same, so paint walks the lines layout placed at the height it placed them
with.

`tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp` is the
row's suite: `normal` stated and initial at 16px and 100px (19, 117, 117,
and 19 for the initial), a declared `20px` and `1.5` untouched (20, 24), and
the row's own case -- an open dialog holding one normal 16px line is 25,
the browser's, not 26.

Suites that had modelled the old constant follow the engine, their meaning
unchanged: 217's decoration baseline is `css_baseline_offset`'s own
expression with `normal_line_height` in it (and no clamp, which the painter
never had); `test_suite.cpp`'s `normal`/inheritance/calc assertions take 19,
24, 11, 9, 21 and 35 where they took 20, 25, 12.5, 10, 22.5 and 37.5; the
Arabic pixel oracle gives its direct command the baseline the HTML fragment
rode; suite 990's `x8`/`x9` rows become the browser's exact 24 and 61.

## What it was measured with

The line box itself, asked of both engines by `tools/watch/chrome.sh` and
`build/litebird --run-script` on one page of seven families at 16px and
100px:

```
Chromium 158: every family  19 / 117
this head:    every family  19 / 117     (before: 20 / 125, every family)
```

The dialog (`<dialog open>` with `margin: 0; padding: 0`, one `Hg` line at
`line-height: normal`): Chromium 25, this head 25 (before: 26).

```
make test                      -> All 1075 engine test suites passed successfully!
make conformance               -> DOM tree-construction 1973/1973 (100.0%)
make js-conformance            -> 1154/1158 (99.7%), 0 crashes, 0 timeouts
make dom-conformance           -> 678/678 (100.0%)
make url-conformance           -> 1188/1188 (100.0%)
make xml-conformance           -> 1718/1718 (100.0%)
make wpt                       -> 9570/9824 subtests, 0 fail and are not listed
make diff-trees                -> 0 differ of 1500 (three passes)
make diff-xml                  -> 0 DIFFER of 4000; 3000/3000 round trips
python3 tools/reference/diff_reference.py
                               -> 35 pages measured, 308 boxes graded:
                                  35 pages agree with Chromium, 0 disagree
make -j2 asan-suite SUITE=tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp
                               -> 1 suite(s) passed, each alone
```

## What is still open

`FontRenderer::draw_text`'s ink-box convention for a run that carries no CSS
baseline offset (`1.25 * font_size` inside the leading expression) is kept:
it is the fallback for callers such as canvas that have no line box, not the
line box itself. And the `font` shorthand's read-back default in
`DomStyleBindings.cpp` still writes `font.size * 1.25` where the shorthand
carries no line-height -- a CSSOM face of the shorthand, not layout's.

Faces whose metrics live only in `OS/2` cannot be read: the loader requires
`hhea` to load a face at all, so every face this engine lays out with has
the three numbers `normal_line_height` rounds.
