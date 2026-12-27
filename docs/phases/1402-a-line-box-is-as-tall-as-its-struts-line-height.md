# Phase 1402 — a line box is as tall as its strut's line-height

The Still open clause of
`docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md` (row 113 of
`AGENTS.md`) named this as "a row of its own": *a line box shorter than its
strut. `line-height: 8px` at `font: 16px` is 9.54px tall here and 8px in
Chromium, because the line's height is taken from the strut's ascent and descent
rather than from its `line-height`.*

Measured on 23 December 2026 through `tools/watch/chrome.sh`, a block holding one
`x` in `font: 16px/<lh>px monospace`:

| `line-height` | 0 | 1 | 4 | 8 | 10 | 12 | 16 | 19 | 20 | 24 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Chromium 158 | 0 | 1 | 4 | 8 | 10 | 12 | 16 | 19 | 20 | 24 |
| before | 5 | 6 | 7 | 9 | 10 | 12 | 16 | 19 | 20 | 24 |

and at `line-height: 8px` moving the font size: 10px, 12px, 16px, 20px are
8, 8, 8, 8 in Chromium where the engine had 8, 8, 9, 10.

## What was wrong

A `line-height` smaller than the face's content area gives **negative
half-leading**: the inline box's half-leading `(line-height - (ascent +
descent)) / 2` is negative, so its top edge is pushed *up* and its baseline sits
below its own bottom edge. That baseline is what `text_baseline` returns —
`css_baseline_offset` computes `ascent + leading / 2` — and `finish_line` let a
fragment's baseline grow the line's ascent with nothing to stop it:

```cpp
ascent = std::max(ascent, *baseline);          // 9 for a 16px/8px line
...
line.rect.height = std::max(max_h, ascent + descent);   // 9, not 8
```

The strut's own ascent was already clamped (`std::min(strut_baseline,
line_height)`, a Phase of its own for `line-height: 0`); the fragments were not.

## What changed

`finish_line` in `src/layout/LayoutBox.cpp` keeps a second ascent for the
*height* — each box's baseline clamped into `[0, rect.height]` — and takes the
line's height from that, while the line's own `baseline` keeps the unclamped
value, which is where the text really is: a line box 8px tall whose text sits
with its baseline 9px down, exactly as Chromium paints it. So `vertical-align`
against the line still uses the true baseline, and the ink that overflows the
line box is the ink's, not the line's.

## What is measured, and by what

`tests/suites/1402-a-line-box-is-as-tall-as-its-struts-line-height.cpp` holds
the ten line-heights above, the same line-height at four font sizes, a two-line
block (2 by 8 rather than 2 by 9), and the two guards that say the clamp did not
make a short line of a tall one (a 40px inline-block and a span whose own
`line-height` is 30px in an 8px line). Every expected value is Chromium
158.0.0's, read through `tools/watch/chrome.sh`; the suite fails on the pre-change
tree and passes after it.

`make -j2 test` 1218/1218; `make reference-diff` 36 pages, 321 boxes, 0
disagreeing; `make render-conformance` 90/90 and 41/41 pages, canvas toDataURL
45016/45016.

## Still open

A smaller *font* inside a short line is a different rule and still differs: at
`line-height: 8px`, a `<span style="font-size: 10px">x</span>` in a 16px line is
9px here and 10px in Chromium 158 (measured in the same probe, and true on the
pre-change tree as well, so not this phase's). It is in
`docs/tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md`.
