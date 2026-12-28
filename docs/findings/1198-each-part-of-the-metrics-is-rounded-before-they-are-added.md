# 1198. Chromium rounds each part of a face's metrics before adding them, and the engine multiplied the font size

Row `docs/tasks/1070-an-open-dialog-is-one-pixel-taller-than-the-browser.md`,
mended by [phase 1198](../phases/1198-line-box-normal-is-the-faces-own-metrics.md).
One number, written in six places.

## What was wrong

`line-height: normal` is not a number a spec picks: it is the face's own
ascent, descent and line gap. Chromium reads them from the font, **rounds
each to a whole pixel, and adds** (`SimpleFontData`: `lroundf` on all three).
DejaVu Sans at 16px is 15 + 4 + 0 = 19; at 100px, 93 + 24 + 0 = 117. The
engine answered `font_size * 1.25f` instead -- 20 and 125 -- in
`effective_line_height()` and again by hand in the word-wrap measure, the
standalone `<br>`, and both standalone-text paint paths.

The rounding of each part matters: the sum of the parts is 116.4 at 100px,
whose rounding is 116, and the browser says 117.

The row's own symptom follows from it: a dialog body is exactly the height
of the lines in it, so one normal 16px line made the dialog 26 here and 25
in the browser, and everything after the dialog sat a pixel low. `main` has
the same 1.25, so the fault was not #1070's. Suite 990 had met it from the
other side -- its `x8`/`x9` control rows could only be written `>24`/`>61`
because the engine's span boxes were 24.5 and 62 where the browser's are 24
and 61.

## What the answer turned out to be

Take the number from the face, the way the browser does:

- read hhea's `lineGap` beside the ascent and descent the loader already
  read;
- pick the face once (`line_face`), so `em_ascent_descent` and
  `normal_line_height` cannot disagree about which face's metrics a line
  box is;
- scale and `lround` each of the three, then add;
- let `effective_line_height()`'s `normal` arm answer from it, and delete
  the four hand-written copies of the constant.

Declared line-heights (number, percentage, length) never touched this path
and answer as they did. Where no face is loaded the flat 1.25em stays, as
the documented fallback.

## What it was measured with

`tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp`: `normal`
stated and initial (19 at 16px, 117 at 100px), `20px` and `1.5` untouched,
and the open dialog at 25.

```
make -j2 suite SUITE=tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp
  -> 1 suite(s) passed
make -j2 asan-suite SUITE=tests/suites/1198-line-height-normal-is-the-fonts-own-metrics.cpp
  -> 1 suite(s) passed, each alone
```

Both engines on one probe page, seven families at 16px and 100px
(`tools/watch/chrome.sh` against `build/litebird --run-script`): Chromium
19/117 everywhere, this head 19/117 everywhere, before 20/125 everywhere.
The dialog probe: 25 = 25, before 26 against 25.

`make test` 1075/1075; `reference-diff` 35 pages, 308 boxes, 0 disagree;
the corpus checks as listed in the phase file.

## What is still open

The ink-box convention inside `draw_text` for a run with no CSS baseline
offset (canvas and friends -- no line box exists to be wrong about) still
leads with `1.25 * font_size`, and the `font` shorthand's read-back default
in `DomStyleBindings.cpp` still writes `size * 1.25` where the shorthand
says no line-height. Both are outside layout's line box; the shorthand's is
the row of #1167's family.
