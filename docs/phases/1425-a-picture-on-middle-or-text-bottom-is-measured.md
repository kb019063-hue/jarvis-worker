# A picture on `middle` or `text-bottom` is measured as the browser measures it

**Phase 1425** closes the row of Phase 1386's leftovers: a plain picture with
`vertical-align: middle` or `text-bottom` was centred in its line, or put on the line's bottom,
and so was up to a half-pixel off `middle` and a pixel off `text-bottom` from Chromium 158. The
text baseline it sits on was also a pixel off at three sizes. All three are fixed here.

What changed:

- A plain picture (an `ImageNode` that is not block-level, iframes included) with `middle` or
  `text-bottom` is a box of its line, placed by its extent above the baseline `A`. `middle` has
  `A = h/2 + x/2`, its midpoint half an x-height above the baseline, with the x-height that
  `FontRenderer::decoration_lines` measures from the rasterized `x` (9px at 16px, 6px at 10px).
  The x-height and the descent are those of the parent box's font, not the picture's: CSS 2.1
  §10.8.1 gives them to the parent, so a picture with its own `font-size` in a 16px line is still
  placed by the 16px font. The picture's own `vertical-align` is what is used.
  `text-bottom` has `A = h - D`, its bottom on the font's descent `D` below the baseline, rounded
  as Chromium rounds it. The line's ascent and descent take `A` and `h - A`, as they already do
  for a picture on the baseline (`finish_line` in `src/layout/LayoutBox.cpp`,
  `replaced_image_ascent`).
- `FontRenderer::css_baseline_offset` rounds the ascent and the descent to whole pixels before it
  takes the half-leading (`src/render/FontRenderer.cpp`). This is the text baseline of every line,
  so the change is wider than the picture: it is what makes 14px/20px, 20px/24px and 40px/52px
  agree with Chromium, and the other sizes that already agreed still do.

The engine's `middle` and `text-bottom` for text fragments and for pictures in an inline box that
is not the picture's own are unchanged: the new branch takes only plain pictures.

## Verification

- `tests/suites/1425-a-picture-on-middle-or-text-bottom-is-measured.cpp` holds one page and
  Chromium 158's line for each of its 256 pictures (`tools/watch/chrome.sh`), and the engine
  is asserted to print the same lines. The cases are `middle` and `text-bottom` at every picture
  height 1 to 44 in `16px/20px` and `10px/12px`, the baselines at `14px/20px`, `20px/24px`,
  `40px/52px`, `24px/30px` and `18px/26px` with pictures of 1, 9, 20 and 33px, with and without
  text beside them, all in `monospace`.
- Before the change, on the same engine without this phase: `middle` at 20px in 16px/20px was 20 where
  Chromium gives 20.5; `text-bottom` at 20px was 20 where Chromium gives 21 (Phase 1386's table); and the
  text baseline was 14, 18 and 39 at 14px/20px, 20px/24px and 40px/52px, where Chromium gives 15, 19 and 40.
- `make test` exits 0 and prints 1238 `PASSED`, including
  `a_picture_on_middle_or_text_bottom_is_placed_as_the_browser_places_it`
  (`tests/suites/1425-a-picture-on-middle-or-text-bottom-is-measured.cpp`, the probe's page and
  output) and suite 1197's iframe, which the 1386 phase corrected to 204.
- `make reference-diff`: 36 pages measured against Chromium, 321 boxes, 0 disagree.
- `make render-conformance`: exit 0 (45016 of 45016 canvas checks agree).
- `python3 tools/reftests/run_reftests.py --binary build/litebird`: 502 pairs, 368 agree, 134
  disagree. The ledger records exactly those 134 and no others (exit 0).

## Still open

- Not measured against Chromium: a `middle` or `text-bottom` picture inside an inline box whose
  font is not the block's. The picture takes the font of its parent box, as §10.8.1 gives; the
  probe has no such case, so it is not verified against Chromium.
- The landing trial's `trial.html` (a picture with `font-size: 40px` in a line with the default
  font family) gives 20.5 / 0.5 on the engine and on the landing browser. The reference Chromium
  in this sandbox gives 20.625 / 0.625 for that page, and 12.25 where the landing browser and the
  engine give 12 for `mid_imgfs10`. The gap appears only with the default font family; with the
  `monospace` probe the sandbox and the engine agree exactly. The engine is not tuned to either.
