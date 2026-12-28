# Finding 1503 — the short line shortened its picture

- **Phase:** [1503 — a replaced inline in a short line](../phases/1503-a-replaced-inline-in-a-short-line.md)
- **Suite:** `tests/suites/1503-a-replaced-inline-in-a-short-line.cpp`
- **Task:** [`1402-a-line-box-is-as-tall-as-its-struts-line-height.md`](../tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md), "Still open", second clause
- **Date:** 2026-12-27

## What a page saw

```html
<div style="font:16px/8px monospace"><img src="…" width=8 height=4></div>
```

Chromium 158.0.8127.0: the block is **9** tall and the picture's top is 5 below
it. The engine: **8**, the picture's top 4 below, and every box after the line a
pixel high. The same page at `line-height` 1 and 4 was 4 and 4 where Chromium
answers 6 and 7 — three rows of one fault, not one. With a 20px picture on the same 8px line both engines answer 20 —
the picture decides the line when it is tall, and the strut decides it when the
picture is short.

## Why

`finish_line` clamped the strut's ascent to its own line-height
(`std::min(strut_baseline, line_height)`) — right for the box a strut occupies,
wrong for what the line has to reach. Under a `line-height` smaller than the
face's content area the baseline sits below the strut's bottom edge by half the
negative leading, so the strut reaches from 9 above the baseline (8 of line and 1
of overhang) to 1 above it, and a 4px picture — bottom on that baseline — reaches
from 4 above to 0. The union is 9. `height_ascent + descent` gave 8 + 0.

## What the rule is

The line's height is the union of the boxes on it, measured from the highest edge
above the baseline to the lowest below it, and its baseline is the highest edge
any box claimed. `line-height` bounds the box a strut *is*, not what the line may
reach; a fragment's own ascent stays clamped to its own box, as Phase 1422 made
it.

## What is measured

The ladder of `line-height` 0…24 with an 8×4 and an 8×20 picture, plus a line of
text beside the short picture: 21 of the 22 rows identical to Chromium, the three
short rows (1, 4 and 8) now 6, 7 and 9 with the picture's bottom on the line's
bottom. `line-height: 0` is still 4 where Chromium answers 5 — a zero-height
strut's descent is its own question and was left where it was.

## What stays open

The floor of the strut baseline for replaced inlines (Phase 1386) and the
`vertical-align: middle`/`text-bottom` picture question (Phase 1426) are
neighbouring rows and are unchanged; a zero-height block still lays its lines out
in the 800px fallback width (the `overflow-wrap` row's note).
